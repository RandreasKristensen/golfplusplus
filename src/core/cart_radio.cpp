#include "core/cart_radio.h"

#include "game/text_ids.h"
#include "game/utf8.h"
#include "renderer/hud_overlay.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

namespace {
// How fast a long line scrolls, and the blank dots before it comes round again.
constexpr float scroll_dots_per_second = 8.0f;
constexpr int scroll_gap_columns = 6;
// A button is hit within this share of the step between two buttons' centres.
constexpr float reach_share = 0.5f;
// Towards the seat's left along the knob's face, to find which half the cursor is on.
constexpr float knob_side_meters = 0.01f;

std::optional<glm::vec2> on_screen(const glm::mat4& view_proj, const glm::mat4& cart, const glm::vec3& local) {
    return project_to_screen(view_proj, glm::vec3(cart * glm::vec4(local, 1.0f)));
}

// The line's dots: `height` rows of each glyph's columns, one blank column after each.
std::vector<std::vector<std::uint8_t>> line_columns(const pixel_font_data& font, const std::string& line) {
    std::vector<std::vector<std::uint8_t>> columns;
    for (const char32_t code : decode_utf8(line)) {
        const pixel_glyph& glyph = find_glyph(font, to_upper_letter(code));
        for (int x = 0; x < glyph.width; ++x) {
            std::vector<std::uint8_t> column(static_cast<std::size_t>(font.height), 0);
            for (int y = 0; y < font.height; ++y) {
                column[static_cast<std::size_t>(y)] = glyph.pixels[static_cast<std::size_t>(y * glyph.width + x)];
            }
            columns.push_back(std::move(column));
        }
        columns.emplace_back(static_cast<std::size_t>(font.height), 0);
    }
    return columns;
}
}

std::optional<radio_control> radio_control_at(const glm::mat4& view_proj, const glm::mat4& cart, const prop_model& model,
                                              const glm::vec2& cursor, const float aspect) {
    const auto back = on_screen(view_proj, cart, model.point("radio_back"));
    const auto play = on_screen(view_proj, cart, model.point("radio_play"));
    if (!back || !play) {
        return std::nullopt;
    }
    // Distances in the picture's height, so a reach is round on screen.
    const auto apart = [aspect](const glm::vec2& a, const glm::vec2& b) {
        return glm::length(glm::vec2((a.x - b.x) * aspect, a.y - b.y));
    };
    const float reach = apart(*back, *play) * reach_share;

    const std::array<std::pair<const char*, radio_control>, 5> controls{{{"radio_back", radio_control::back},
                                                                          {"radio_play", radio_control::play},
                                                                          {"radio_next", radio_control::next},
                                                                          {"radio_mix", radio_control::mix},
                                                                          {"radio_volume", radio_control::volume_down}}};
    std::optional<radio_control> nearest;
    float nearest_distance = reach;
    std::optional<glm::vec2> knob;
    for (const auto& [point, control] : controls) {
        const auto at = on_screen(view_proj, cart, model.point(point));
        if (!at) {
            continue;
        }
        if (control == radio_control::volume_down) {
            knob = at;
        }
        const float distance = apart(*at, cursor);
        if (distance <= nearest_distance) {
            nearest = control;
            nearest_distance = distance;
        }
    }
    if (nearest == radio_control::volume_down && knob) {
        const auto left = on_screen(view_proj, cart, model.point("radio_volume") + glm::vec3(knob_side_meters, 0.0f, 0.0f));
        if (left && glm::dot(cursor - *knob, *left - *knob) < 0.0f) {
            nearest = radio_control::volume_up;
        }
    }
    return nearest;
}

radio_hold_step step_radio_hold(const radio_hold& hold, const radio_search& search, const bool down, const bool on_button,
                                const float dt) {
    radio_hold_step step;
    if (!on_button) {
        return step;
    }
    if (!down) {
        step.skip = !radio_searching(hold, search);
        return step;
    }
    radio_hold held = hold;
    held.seconds += dt;
    const float searched = std::max(0.0f, held.seconds - search.hold_seconds) - std::max(0.0f, hold.seconds - search.hold_seconds);
    held.fragment += searched;
    const float speed = held.seconds >= search.hold_seconds + search.fast_after_seconds ? search.fast_speed : search.speed;
    // Each fragment plays forwards, so a jump makes up the rest of the search.
    const float jump = held.control == radio_control::next ? speed - 1.0f : -(speed + 1.0f);
    while (held.fragment >= search.fragment_seconds) {
        held.fragment -= search.fragment_seconds;
        step.seek_seconds += jump * search.fragment_seconds;
    }
    step.hold = held;
    return step;
}

bool radio_searching(const radio_hold& hold, const radio_search& search) {
    return hold.seconds >= search.hold_seconds;
}

std::string radio_face_line(const radio_state& state, const text_assets& text, const bool searching) {
    if (state.no_songs) {
        return lookup_text(text, text_radio_no_songs);
    }
    if (searching && state.playing) {
        const int seconds = static_cast<int>(std::max(0.0f, state.position_seconds));
        const std::string second = std::to_string(seconds % 60);
        return format_text(text, text_radio_search,
                           {{"time", std::to_string(seconds / 60) + ":" + (second.size() < 2 ? "0" : "") + second}});
    }
    if (!state.playing || state.song_name.empty()) {
        return lookup_text(text, state.mix ? text_radio_stopped_mix : text_radio_stopped);
    }
    return format_text(text, state.mix ? text_radio_playing_mix : text_radio_playing, {{"song", state.song_name}});
}

render_radio_face radio_face(const pixel_font_data& font, const std::string& line, const int columns, const float seconds) {
    render_radio_face face;
    face.columns = std::max(0, columns);
    face.rows = font.height;
    face.lit.assign(static_cast<std::size_t>(face.columns * face.rows), 0);
    const std::vector<std::vector<std::uint8_t>> dots = line_columns(font, line);
    const int length = static_cast<int>(dots.size());
    const bool scrolls = length > face.columns + 1;
    const int lap = length + scroll_gap_columns;
    const int offset = scrolls ? static_cast<int>(std::floor(std::max(0.0f, seconds) * scroll_dots_per_second)) % lap : 0;
    for (int column = 0; column < face.columns; ++column) {
        const int source = scrolls ? (column + offset) % lap : column;
        if (source >= length) {
            continue;
        }
        for (int row = 0; row < face.rows; ++row) {
            face.lit[static_cast<std::size_t>(row * face.columns + column)] =
                dots[static_cast<std::size_t>(source)][static_cast<std::size_t>(row)];
        }
    }
    return face;
}
