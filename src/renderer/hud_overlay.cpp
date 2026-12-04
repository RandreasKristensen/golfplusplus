#include "renderer/hud_overlay.h"

#include "renderer/online_overlay.h"
#include "renderer/osd_overlay.h"

#include "game/text_ids.h"
#include "renderer/book_overlay.h"
#include "renderer/control_icons.h"
#include "renderer/pixel_icon_draw.h"
#include "renderer/effect_shelf_layout.h"
#include "renderer/effect_shelf_overlay.h"
#include "renderer/vignette_overlay.h"
#include "renderer/hud_boxes.h"
#include "renderer/hud_panel.h"
#include "renderer/pixel_font.h"
#include "renderer/rangefinder_overlay.h"
#include "renderer/scorecard_overlay.h"
#include "renderer/shot_number_overlay.h"
#include "renderer/ui_rect.h"
#include "renderer/vcr_overlay.h"
#include "renderer/xp_drop_layout.h"

#include <algorithm>
#include <cstdint>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec4.hpp>

namespace {
// An XP drop's icon, in UI grid pixels across.
constexpr float xp_icon_pixels = 14.0f;

void draw_fps_counter(overlay_batch& batch, const text_assets& text, const std::string& label) {
    draw_label(batch, text.font, find_text_style(text, style_debug_fps), label, rect_from_edges(-0.97f, 0.86f, 0.30f, 0.98f));
}

// Developer diagnostics: the lines come from profiling, not the string table.
void draw_profile_overlay(overlay_batch& batch, const text_assets& text, const frame_profile& profile, const std::uint64_t sync_breaches) {
    std::string lines;
    for (const std::string& line : format_profile_overlay_lines(profile)) {
        lines += lines.empty() ? line : "\n" + line;
    }
    lines += "\nSync breaches " + std::to_string(sync_breaches);
    draw_label(batch, text.font, find_text_style(text, style_debug_profile), lines, rect_from_edges(-0.97f, -0.95f, 0.95f, 0.85f));
}

// Top right, under the VCR tag: the club's short name over its full name.
void draw_club_label(overlay_batch& batch, const text_assets& text, const std::string& label, const std::string& name) {
    const ui_rect panel = club_label_box();
    draw_hud_panel(batch, panel);

    const ui_rect inner = inset_rect(panel, glm::vec2(0.02f, 0.012f));
    draw_label(batch, text.font, find_text_style(text, style_hud_club), label, slice_y(inner, 0.0f, 0.66f));
    const ui_rect rule = slice_y(inset_rect(inner, glm::vec2(inner.half_size.x * 0.25f, 0.0f)), 0.67f, 0.69f);
    draw_overlay_quad(batch, rule.center, rule.half_size, hud_outline_color, 0.30f);
    draw_label(batch, text.font, find_text_style(text, style_hud_club_name), name, slice_y(inner, 0.70f, 1.0f));
}

// Top centre, clear of the cart panel, club and XP drops. Empty offline.
void draw_mode_label(overlay_batch& batch, const text_assets& text, const std::string& label) {
    draw_label(batch, text.font, find_text_style(text, style_hud_mode), label, mode_label_box());
}

void draw_xp_drops(overlay_batch& batch, const text_assets& text, const std::vector<render_xp_drop>& drops) {
    const text_style& label_style = find_text_style(text, style_xp_drop);
    for (const xp_drop_slot& slot : layout_xp_drops(drops)) {
        const render_xp_drop& drop = drops[slot.drop];
        const ui_rect& box = slot.box;
        if (batch.grid.width > 0 && batch.grid.height > 0) {
            const glm::vec2 icon_half = effect_pixels(batch.grid, xp_icon_pixels) * 0.5f;
            draw_pixel_icon(batch, drop.icon, ui_rect{glm::vec2(rect_left(box) + 0.05f, box.center.y), icon_half}, slot.alpha);
        }

        // No panel: a dark copy a hair below and right keeps the text readable on the picture.
        const std::string label = format_text(text, text_hud_xp_drop, {{"xp", std::to_string(drop.xp)}});
        const ui_rect text_box = rect_from_edges(rect_left(box) + 0.10f, rect_bottom(box) + 0.004f, rect_right(box), rect_top(box) - 0.004f);
        const glm::vec2 shadow = glm::vec2(0.008f, -0.014f);
        const text_layout shadow_layout = layout_text(text.font, label_style, label, ui_rect{text_box.center + shadow, text_box.half_size}, batch.grid);
        draw_text_layout(batch, text.font, shadow_layout, glm::vec3(0.04f, 0.035f, 0.03f), slot.alpha);
        draw_text_layout(batch, text.font, layout_text(text.font, label_style, label, text_box, batch.grid), label_style.color, slot.alpha);
    }
}

}

std::optional<glm::vec2> project_to_screen(const glm::mat4& view_proj, const glm::vec3& world_position) {
    const glm::vec4 clip = view_proj * glm::vec4(world_position, 1.0f);
    if (clip.w <= 0.0f) {
        return std::nullopt;
    }
    const glm::vec3 ndc = glm::vec3(clip) / clip.w;
    if (ndc.z < -1.0f || ndc.z > 1.0f) {
        return std::nullopt;
    }
    return glm::vec2(ndc.x, ndc.y);
}

void draw_hud(overlay_batch& batch, const text_assets& text, const render_data& data, const glm::mat4& view_proj) {
    for (const vignette_look& look : data.vignettes) {
        draw_vignette(batch, look.colour, look.strength);
    }
    draw_name_tags(batch, text, data.name_tags, view_proj,
                   data.show_rangefinder ? std::optional<float>(data.rangefinder_eyepiece.magnification) : std::nullopt);
    if (data.show_scorecard) {
        draw_compact_scorecard(batch, text, data.scorecard);
    }
    if (data.show_rangefinder) {
        draw_rangefinder(batch, text, data, view_proj);
    }
    draw_mode_label(batch, text, data.mode_label);
    draw_club_label(batch, text, data.selected_club_label, data.selected_club_name);
    draw_effect_shelf(batch, text, data.effect_squares, data.effect_cursor);
    draw_xp_drops(batch, text, data.xp_drops);
    if (data.shot_number) {
        draw_shot_number(batch, text, *data.shot_number, view_proj);
    }
    if (data.pace_number) {
        draw_shot_number(batch, text, *data.pace_number, view_proj);
    }
    draw_green_read(batch, data.green_read_dots, view_proj);
    draw_world_segments(batch, data.solid_outlines, view_proj);
    draw_shot_preview(batch, data, view_proj);
    if (data.show_swing_clock) {
        draw_swing_clock(batch, text, data.swing_backswing, data.swing_backswing_max, data.swing_meter,
                         data.swing_mistimed);
        draw_setup_word(batch, text, data.setup_word);
    }
    if (data.bag_shown) {
        draw_bag_pictogram(batch, *data.bag_shown);
    }
    if (data.club_picker) {
        draw_club_picker(batch, text, *data.club_picker);
    } else if (data.key_hints != nullptr) {
        draw_key_hints(batch, text, data.key_hints);
    } else if (data.show_bag_hints) {
        draw_bag_hints(batch, text);
    }
    if (data.show_interact_prompt) {
        draw_interact_prompt(batch, text);
    }
    draw_give_up_prompt(batch, text, data.give_up_label);
    draw_notice(batch, text, data.notice_label, data.notice_severity);
    draw_effect_tooltip(batch, text, data.effect_squares, data.effect_cursor);
    if (data.book) {
        draw_book(batch, text, *data.book);
    }
}

void draw_debug_text(overlay_batch& batch, const text_assets& text, const render_data& data) {
    draw_fps_counter(batch, text, data.fps_label);
    if (data.profile_summary) { draw_profile_overlay(batch, text, *data.profile_summary, data.sync_breaches); }
}
