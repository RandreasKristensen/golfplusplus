#include "doctest.h"

#include "core/cart_radio.h"
#include "core/settings_menu.h"
#include "game/text_ids.h"
#include "renderer/cart_batch.h"
#include "renderer/hud_overlay.h"
#include "test_support.h"

#include <algorithm>
#include <string>
#include <vector>

#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec4.hpp>

namespace {
constexpr float aspect = 4.0f / 3.0f;

// A cart standing at the origin facing +z, seen from the driver's eye
// looking at its radio.
struct seat_view {
    const prop_model& model = test_props().at("golf_cart");
    render_cart cart;
    glm::mat4 frame = cart_frame(cart);
    glm::mat4 view_proj{1.0f};

    seat_view() {
        const glm::vec3 eye(frame * glm::vec4(0.3f, 1.2f, -0.1f, 1.0f));
        view_proj = glm::perspective(glm::radians(60.0f), aspect, 0.1f, 100.0f) *
            glm::lookAt(eye, at("radio_display_center"), glm::vec3(0.0f, 1.0f, 0.0f));
    }
    glm::vec3 at(const char* point) const { return glm::vec3(frame * glm::vec4(model.point(point), 1.0f)); }
    glm::vec2 screen(const char* point) const { return *project_to_screen(view_proj, at(point)); }
    std::optional<radio_control> click(const glm::vec2& cursor) const {
        return radio_control_at(view_proj, frame, model, cursor, aspect);
    }
};
}

TEST_CASE("a click on the radio's face finds the button drawn under it, back to mix from the seat's left") {
    const seat_view seat;
    CHECK(seat.click(seat.screen("radio_back")) == radio_control::back);
    CHECK(seat.click(seat.screen("radio_play")) == radio_control::play);
    CHECK(seat.click(seat.screen("radio_next")) == radio_control::next);
    CHECK(seat.click(seat.screen("radio_mix")) == radio_control::mix);
    // Seen from the seat the buttons run left to right and sit under the display.
    CHECK(seat.screen("radio_back").x < seat.screen("radio_play").x);
    CHECK(seat.screen("radio_play").x < seat.screen("radio_next").x);
    CHECK(seat.screen("radio_next").x < seat.screen("radio_mix").x);
    CHECK(seat.screen("radio_mix").x < seat.screen("radio_volume").x);
    CHECK(seat.screen("radio_play").y < seat.screen("radio_display_center").y);
    // Nothing is hit away from the radio.
    CHECK(!seat.click(glm::vec2(0.0f, 0.9f)).has_value());
}

TEST_CASE("the volume knob turns down on its left half and up on its right") {
    const seat_view seat;
    const glm::vec2 knob = seat.screen("radio_volume");
    const float nudge = (seat.screen("radio_play").x - seat.screen("radio_back").x) * 0.2f;
    CHECK(seat.click(knob - glm::vec2(nudge, 0.0f)) == radio_control::volume_down);
    CHECK(seat.click(knob + glm::vec2(nudge, 0.0f)) == radio_control::volume_up);
}

TEST_CASE("the radio's face says the song, a mix, stop or that the folder is empty") {
    const text_assets& text = shipped_text_assets();
    radio_state state;
    CHECK(radio_face_line(state, text, false) == lookup_text(text, text_radio_stopped));
    state.mix = true;
    CHECK(radio_face_line(state, text, false) == lookup_text(text, text_radio_stopped_mix));
    state.playing = true;
    state.song_name = "Track 2";
    CHECK(radio_face_line(state, text, false) == format_text(text, text_radio_playing_mix, {{"song", "Track 2"}}));
    state.mix = false;
    CHECK(radio_face_line(state, text, false) == "Track 2");
    state.no_songs = true;
    CHECK(radio_face_line(state, text, false) == lookup_text(text, text_radio_no_songs));
}

TEST_CASE("a short line stands still on the display and a long one scrolls leftwards") {
    const pixel_font_data& font = shipped_text_assets().font;
    const render_radio_face still = radio_face(font, "A", 30, 0.0f);
    REQUIRE(still.rows == font.height);
    REQUIRE(still.lit.size() == static_cast<std::size_t>(30 * font.height));
    const pixel_glyph& a = find_glyph(font, U'A');
    for (int row = 0; row < font.height; ++row) {
        CHECK(still.lit[static_cast<std::size_t>(row * 30)] == a.pixels[static_cast<std::size_t>(row * a.width)]);
    }
    CHECK(radio_face(font, "A", 30, 5.0f).lit == still.lit);

    // A second on, the long line has moved eight dots to the left.
    const std::string line = "A LONG SONG NAME THAT CANNOT FIT";
    const render_radio_face first = radio_face(font, line, 20, 0.0f);
    const render_radio_face later = radio_face(font, line, 20, 1.0f);
    CHECK(first.lit != later.lit);
    for (int row = 0; row < font.height; ++row) {
        for (int column = 0; column + 8 < 20; ++column) {
            CHECK(later.lit[static_cast<std::size_t>(row * 20 + column)] ==
                  first.lit[static_cast<std::size_t>(row * 20 + column + 8)]);
        }
    }
}

TEST_CASE("the radio's lit dots are drawn on its display where the camera sees it") {
    const seat_view seat;
    const pixel_font_data& font = shipped_text_assets().font;
    const int columns = radio_face_columns(seat.model, font.height);
    REQUIRE(columns > 20);

    render_cart lit = seat.cart;
    lit.radio = radio_face(font, "RADIO", columns, 0.0f);
    prop_batch dark_batch;
    prop_batch lit_batch;
    append_cart_model(dark_batch, seat.cart, seat.model, scene_colors{});
    append_cart_model(lit_batch, lit, seat.model, scene_colors{});
    REQUIRE(lit_batch.opaque_vertices().size() > dark_batch.opaque_vertices().size());

    // Every dot is on the display as projected, the first letter's on its left.
    const glm::vec3 centre = seat.model.point("radio_display_center");
    const glm::vec3 half = seat.model.point("radio_display_size") * 0.5f;
    glm::vec2 low(1.0f);
    glm::vec2 high(-1.0f);
    for (const float x : {-1.0f, 1.0f}) {
        for (const float y : {-1.0f, 1.0f}) {
            const glm::vec3 corner = centre + glm::vec3(half.x * x, half.y * y, 0.0f);
            const glm::vec2 seen = *project_to_screen(seat.view_proj, glm::vec3(seat.frame * glm::vec4(corner, 1.0f)));
            low = glm::min(low, seen);
            high = glm::max(high, seen);
        }
    }
    const glm::vec3 dot_color = seat.model.color("radio_lit");
    float leftmost = 1.0f;
    for (const prop_vertex& vertex : lit_batch.opaque_vertices()) {
        if (vertex.color != dot_color) {
            continue;
        }
        const std::optional<glm::vec2> at = project_to_screen(seat.view_proj, vertex.position);
        REQUIRE(at.has_value());
        CHECK(at->x >= low.x);
        CHECK(at->x <= high.x);
        CHECK(at->y >= low.y);
        CHECK(at->y <= high.y);
        leftmost = std::min(leftmost, at->x);
    }
    CHECK(leftmost < (low.x + high.x) * 0.5f);
}

TEST_CASE("the music folder's tile opens it and shows where it is, and is never stored") {
    const game_content& content = shipped_content();
    const setting_definition* folder = find_setting(content.settings, "music_folder");
    REQUIRE(folder != nullptr);
    CHECK(folder->action == setting_action_open_music_folder);

    std::vector<std::string> labels;
    for (const setting_definition& definition : content.settings) {
        labels.push_back(lookup_text(shipped_text_assets(), definition.label_key.c_str()));
    }
    const auto index = static_cast<int>(folder - content.settings.data());
    settings_view view;
    view.selection = index;
    settings_values values;
    input_state input;
    input.enter.pressed = true;
    std::vector<ui_sound> sounds;
    const settings_menu_result result = update_settings_menu(view, values, content.settings, labels, input, {}, sounds);
    CHECK(result.action == setting_action_open_music_folder);
    CHECK(!result.changed);
    CHECK(values.empty());

    const render_startup_menu menu =
        make_settings_menu_render_data(view, values, content.settings, shipped_text_assets(), "C:/Users/me/golf++/music");
    CHECK(menu.message.find("C:/Users/me/golf++/music") != std::string::npos);
    CHECK(settings_to_text({{"music_folder", 1}}, content.settings).find("music_folder") == std::string::npos);
}

TEST_CASE("while searching the radio's face says how far into the song, minutes and seconds") {
    const text_assets& text = shipped_text_assets();
    radio_state state;
    state.playing = true;
    state.song_name = "Track 2";
    state.position_seconds = 83.7f;
    CHECK(radio_face_line(state, text, true) == format_text(text, text_radio_search, {{"time", "1:23"}}));
    state.position_seconds = 5.0f;
    CHECK(radio_face_line(state, text, true) == format_text(text, text_radio_search, {{"time", "0:05"}}));
}

namespace {
const radio_search search{0.35f, 0.1f, 4.0f, 12.0f, 2.0f};

// `hold` held down on its button for `seconds` in `dt` steps, summing the song's moves.
radio_hold_step held_for(radio_hold hold, const float seconds, float& moved, const float dt = 0.01f) {
    radio_hold_step step{hold};
    for (float t = 0.0f; t < seconds - dt * 0.5f; t += dt) {
        step = step_radio_hold(*step.hold, search, true, true, dt);
        moved += step.seek_seconds;
        CHECK(step.hold);
        if (!step.hold) {
            break;
        }
    }
    return step;
}
}

TEST_CASE("a tap on back or next skips when let go and never moves the song") {
    float moved = 0.0f;
    const radio_hold_step held = held_for(radio_hold{radio_control::next}, 0.2f, moved);
    CHECK(moved == 0.0f);
    CHECK(!held.skip);
    CHECK(!radio_searching(*held.hold, search));
    const radio_hold_step let_go = step_radio_hold(*held.hold, search, false, true, 0.01f);
    CHECK(let_go.skip);
    CHECK(!let_go.hold);
}

TEST_CASE("holding next searches forwards at speed, faster later, and letting go does not skip") {
    float moved = 0.0f;
    radio_hold_step step = held_for(radio_hold{radio_control::next}, 1.36f, moved);
    CHECK(radio_searching(*step.hold, search));
    // One second searched at 4x: the song played one second and jumped three.
    CHECK(near(moved, 3.0f, 0.01f));
    moved = 0.0f;
    step = held_for(*step.hold, 2.0f, moved);
    // About one more second at 4x, then one at 12x.
    CHECK(moved > 13.9f);
    CHECK(moved < 14.9f);
    const radio_hold_step let_go = step_radio_hold(*step.hold, search, false, true, 0.01f);
    CHECK(!let_go.skip);
    CHECK(!let_go.hold);
}

TEST_CASE("holding back searches backwards against the song playing on") {
    float moved = 0.0f;
    held_for(radio_hold{radio_control::back}, 1.36f, moved);
    // The song goes back four seconds while one plays: five jumped back.
    CHECK(near(moved, -5.0f, 0.01f));
}

TEST_CASE("the search jumps once a fragment has played, so the song is heard between jumps") {
    float moved = 0.0f;
    radio_hold_step step = held_for(radio_hold{radio_control::next}, 0.35f + 0.05f, moved);
    CHECK(moved == 0.0f);
    step = step_radio_hold(*step.hold, search, true, true, 0.06f);
    CHECK(near(step.seek_seconds, 0.3f, 0.001f));
}

TEST_CASE("moving off the held button drops the hold without a skip") {
    float moved = 0.0f;
    const radio_hold_step held = held_for(radio_hold{radio_control::back}, 0.1f, moved);
    const radio_hold_step off = step_radio_hold(*held.hold, search, true, false, 0.01f);
    CHECK(!off.hold);
    CHECK(!off.skip);
    CHECK(off.seek_seconds == 0.0f);
}
