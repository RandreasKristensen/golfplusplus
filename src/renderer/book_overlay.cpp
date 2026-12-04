#include "renderer/book_overlay.h"

#include "game/text_ids.h"
#include "renderer/effect_shelf_layout.h"
#include "renderer/effect_shelf_overlay.h"
#include "renderer/pixel_font.h"
#include "renderer/pixel_icon_draw.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace {
// The open book: two pages either side of the spine, the cover a little
// larger all round, the whole left of centre so the bookmarks fit beside it.
constexpr float spine_x = -0.06f;
constexpr float page_half_width = 0.43f;
constexpr float page_half_height = 0.50f;
constexpr float held_y = -0.08f;
constexpr float hidden_y = -1.6f;  // below the view, shut
constexpr glm::vec2 cover_margin(0.025f, 0.03f);
// The first part of `openness` raises the shut book; the rest opens it.
constexpr float rise_share = 0.5f;
// Text and bookmarks show only from here on, so they never squeeze with the page.
constexpr float text_from = 0.95f;
// Bookmarks: tucked under the cover's right edge, standing out of it.
constexpr float mark_tuck = 0.04f;
constexpr float mark_out = 0.10f;
constexpr float mark_current_out = 0.13f;
constexpr float mark_half_height = 0.085f;
constexpr float mark_step = 0.20f;
constexpr float marks_from_top = 0.03f;
// A page's outer bottom corner turns it.
constexpr glm::vec2 corner_size(0.09f, 0.12f);
constexpr glm::vec2 dog_ear(0.012f, 0.016f);
// In UI grid pixels.
constexpr float icon_pixels = 14.0f;
constexpr float stamp_border_pixels = 1.0f;
constexpr std::size_t stamp_lines = 3;

const glm::vec3 cover_color(0.20f, 0.10f, 0.06f);
const glm::vec3 paper_color(0.86f, 0.82f, 0.70f);
const glm::vec3 rule_color(0.62f, 0.56f, 0.44f);
const glm::vec3 band_color(0.80f, 0.75f, 0.62f);
const glm::vec3 corner_color(0.74f, 0.69f, 0.56f);
const std::array<glm::vec3, 5> mark_colors{{glm::vec3(0.48f, 0.18f, 0.18f), glm::vec3(0.18f, 0.31f, 0.48f),
                                            glm::vec3(0.18f, 0.42f, 0.24f), glm::vec3(0.54f, 0.42f, 0.12f),
                                            glm::vec3(0.35f, 0.23f, 0.42f)}};
const std::array<glm::vec3, 5> stamp_inks{{glm::vec3(0.48f, 0.18f, 0.18f), glm::vec3(0.18f, 0.31f, 0.48f),
                                           glm::vec3(0.18f, 0.42f, 0.24f), glm::vec3(0.35f, 0.23f, 0.42f),
                                           glm::vec3(0.54f, 0.35f, 0.12f)}};

float smooth(const float t) {
    const float x = std::clamp(t, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

ui_rect page_inner(const ui_rect& page) {
    return inset_rect(page, glm::vec2(0.035f, 0.035f));
}

ui_rect page_body(const ui_rect& page) {
    return slice_y(page_inner(page), 0.11f, 0.93f);
}

ui_rect grid_cell(const ui_rect& area, const int index, const int columns, const int rows) {
    const ui_rect row = rect_row(area, index / columns, rows);
    const float column = static_cast<float>(index % columns);
    const float across = static_cast<float>(columns);
    return slice_x(row, column / across, (column + 1.0f) / across);
}

glm::vec2 icon_half_size(const overlay_grid& grid) {
    return grid.width > 0 && grid.height > 0 ? effect_pixels(grid, icon_pixels) * 0.5f : glm::vec2(0.025f, 0.035f);
}

void draw_frame(overlay_batch& batch, const ui_rect& box, const glm::vec2 thickness, const glm::vec3 color) {
    const glm::vec2 across(box.half_size.x, thickness.y * 0.5f);
    const glm::vec2 down(thickness.x * 0.5f, box.half_size.y);
    draw_overlay_quad(batch, glm::vec2(box.center.x, rect_top(box) - across.y), across, color, 1.0f);
    draw_overlay_quad(batch, glm::vec2(box.center.x, rect_bottom(box) + across.y), across, color, 1.0f);
    draw_overlay_quad(batch, glm::vec2(rect_left(box) + down.x, box.center.y), down, color, 1.0f);
    draw_overlay_quad(batch, glm::vec2(rect_right(box) - down.x, box.center.y), down, color, 1.0f);
}

void draw_lines(overlay_batch& batch, const text_assets& text, const render_book_page& page, const ui_rect& body) {
    const text_style& name_style = find_text_style(text, style_book_line);
    const text_style& heading_style = find_text_style(text, style_book_heading);
    const text_style& value_style = find_text_style(text, style_book_value);
    for (std::size_t i = 0; i < page.lines.size() && i < static_cast<std::size_t>(book_page_lines); ++i) {
        const render_book_line& line = page.lines[i];
        const ui_rect row = rect_row(body, static_cast<int>(i), book_page_lines);
        if (line.heading) {
            draw_overlay_quad(batch, row.center, row.half_size, band_color, 1.0f);
        }
        const float split = line.value.empty() ? 1.0f : 0.62f;
        draw_label(batch, text.font, line.heading ? heading_style : name_style, line.text, slice_x(row, 0.0f, split));
        if (!line.value.empty()) {
            draw_label(batch, text.font, value_style, line.value, slice_x(row, split, 1.0f));
        }
    }
}

void draw_skills(overlay_batch& batch, const text_assets& text, const render_book_page& page, const ui_rect& box) {
    const glm::vec2 icon_half = icon_half_size(batch.grid);
    for (std::size_t i = 0; i < page.skills.size() && i < static_cast<std::size_t>(book_page_skills); ++i) {
        const ui_rect tile = book_skill_tile(box, static_cast<int>(i));
        draw_overlay_quad(batch, tile.center, tile.half_size, band_color, 1.0f);
        const glm::vec2 icon_center(rect_left(tile) + icon_half.x * 1.6f, tile.center.y);
        draw_pixel_icon(batch, page.skills[i].icon, ui_rect{icon_center, icon_half}, 1.0f, true);
        draw_label(batch, text.font, find_text_style(text, style_book_value), page.skills[i].level, slice_x(tile, 0.5f, 0.92f));
    }
}

void draw_stamps(overlay_batch& batch, const text_assets& text, const render_book_page& page, const ui_rect& box) {
    const text_style& style = find_text_style(text, style_book_stamp);
    const glm::vec2 border = batch.grid.width > 0 && batch.grid.height > 0 ? effect_pixels(batch.grid, stamp_border_pixels)
                                                                          : glm::vec2(0.004f);
    for (std::size_t i = 0; i < page.stamps.size() && i < static_cast<std::size_t>(book_page_stamps); ++i) {
        const render_book_stamp& stamp = page.stamps[i];
        const glm::vec3 ink = stamp_inks[static_cast<std::size_t>(stamp.ink) % stamp_inks.size()];
        const ui_rect frame = book_stamp(box, static_cast<int>(i));
        draw_frame(batch, frame, border, ink);
        const ui_rect inside = inset_rect(frame, glm::vec2(0.012f, 0.02f));
        // Up to three lines, as a group in the middle.
        const float line_height = inside.half_size.y * 2.0f / static_cast<float>(stamp_lines);
        const float top = inside.center.y + line_height * static_cast<float>(stamp.lines.size()) * 0.5f;
        for (std::size_t line = 0; line < stamp.lines.size() && line < stamp_lines; ++line) {
            const ui_rect row{glm::vec2(inside.center.x, top - line_height * (static_cast<float>(line) + 0.5f)),
                              glm::vec2(inside.half_size.x, line_height * 0.5f)};
            draw_text_layout(batch, text.font, layout_text(text.font, style, stamp.lines[line], row, batch.grid), ink);
        }
    }
}

void draw_page(overlay_batch& batch, const text_assets& text, const render_book_page& page, const ui_rect& box) {
    if (page.number == 0) {
        return;
    }
    const ui_rect inner = page_inner(box);
    if (!page.title.empty()) {
        draw_label(batch, text.font, find_text_style(text, style_book_title), page.title, slice_y(inner, 0.0f, 0.085f));
        const ui_rect rule = slice_y(inner, 0.095f, 0.10f);
        draw_overlay_quad(batch, rule.center, rule.half_size, rule_color, 1.0f);
    }
    const ui_rect body = page_body(box);
    draw_lines(batch, text, page, body);
    draw_skills(batch, text, page, box);
    draw_stamps(batch, text, page, box);
    draw_label(batch, text.font, find_text_style(text, style_book_number), std::to_string(page.number),
               slice_y(inner, 0.94f, 1.0f));
}

ui_rect corner(const ui_rect& page, const bool left) {
    const float x = left ? rect_left(page) + corner_size.x * 0.5f : rect_right(page) - corner_size.x * 0.5f;
    return ui_rect{glm::vec2(x, rect_bottom(page) + corner_size.y * 0.5f), corner_size * 0.5f};
}

void draw_tooltips(overlay_batch& batch, const text_assets& text, const render_book& book, const book_layout& layout) {
    if (!book.cursor) {
        return;
    }
    const glm::vec2 point = *book.cursor;
    if (const std::optional<std::size_t> mark = book_mark_at(layout, point)) {
        draw_tooltip(batch, text, render_effect_square{{}, false, {}, book.marks[*mark].name, {}, {}}, layout.marks[*mark], point);
        return;
    }
    const std::array<std::pair<const render_book_page*, ui_rect>, 2> pages{
        {{&book.left, layout.left_page}, {&book.right, layout.right_page}}};
    for (const auto& [page, box] : pages) {
        for (std::size_t i = 0; i < page->skills.size(); ++i) {
            const ui_rect tile = book_skill_tile(box, static_cast<int>(i));
            if (rect_contains(tile, point)) {
                const render_book_skill& skill = page->skills[i];
                draw_tooltip(batch, text, render_effect_square{{}, false, {}, skill.name, {}, skill.about}, tile, point);
                return;
            }
        }
    }
}
}

book_layout layout_book(const float openness, const std::size_t mark_count, const int current) {
    const float rise = smooth(openness / rise_share);
    const float open = smooth((openness - rise_share) / (1.0f - rise_share));
    const float y = hidden_y + (held_y - hidden_y) * rise;
    book_layout layout;
    layout.right_page = ui_rect{glm::vec2(spine_x + page_half_width, y), glm::vec2(page_half_width, page_half_height)};
    const float left_width = page_half_width * open;
    layout.left_page = ui_rect{glm::vec2(spine_x - left_width, y), glm::vec2(left_width, page_half_height)};
    const float left_edge = spine_x - 2.0f * left_width;
    const float right_edge = spine_x + 2.0f * page_half_width;
    layout.cover = ui_rect{glm::vec2((left_edge + right_edge) * 0.5f, y),
                           glm::vec2((right_edge - left_edge) * 0.5f, page_half_height) + cover_margin};
    const float top = rect_top(layout.right_page) - marks_from_top;
    for (std::size_t i = 0; i < mark_count; ++i) {
        const float out = static_cast<int>(i) == current ? mark_current_out : mark_out;
        const float from = rect_right(layout.cover) - mark_tuck;
        const float to = rect_right(layout.cover) + out;
        const float center_y = top - mark_half_height - mark_step * static_cast<float>(i);
        layout.marks.push_back(ui_rect{glm::vec2((from + to) * 0.5f, center_y), glm::vec2((to - from) * 0.5f, mark_half_height)});
    }
    return layout;
}

ui_rect book_skill_tile(const ui_rect& page, const int index) {
    const ui_rect body = page_body(page);
    return inset_rect(grid_cell(body, index, book_skill_columns, book_page_skills / book_skill_columns), glm::vec2(0.006f, 0.008f));
}

ui_rect book_stamp(const ui_rect& page, const int index) {
    const ui_rect body = page_body(page);
    return inset_rect(grid_cell(body, index, book_stamp_columns, book_page_stamps / book_stamp_columns), glm::vec2(0.015f, 0.015f));
}

std::optional<std::size_t> book_mark_at(const book_layout& layout, const glm::vec2 point) {
    for (std::size_t i = 0; i < layout.marks.size(); ++i) {
        // Only the part standing out of the cover is there to point at.
        if (rect_contains(layout.marks[i], point) && point.x > rect_right(layout.cover)) {
            return i;
        }
    }
    return std::nullopt;
}

int book_turn_at(const book_layout& layout, const glm::vec2 point) {
    if (layout.left_page.half_size.x > 0.0f && rect_contains(corner(layout.left_page, true), point)) {
        return -1;
    }
    return rect_contains(corner(layout.right_page, false), point) ? 1 : 0;
}

void draw_book(overlay_batch& batch, const text_assets& text, const render_book& book) {
    if (book.openness <= 0.0f) {
        return;
    }
    const bool lies_open = book.openness >= text_from;
    const book_layout layout = layout_book(book.openness, lies_open ? book.marks.size() : 0, book.mark);
    const std::optional<std::size_t> pointed = book.cursor ? book_mark_at(layout, *book.cursor) : std::nullopt;
    const glm::vec2 icon_half = icon_half_size(batch.grid);
    for (std::size_t i = 0; i < layout.marks.size(); ++i) {
        const ui_rect& mark = layout.marks[i];
        const glm::vec3 color = mark_colors[i % mark_colors.size()] * (pointed == i ? 1.25f : 1.0f);
        draw_overlay_quad(batch, mark.center, mark.half_size, color, 1.0f);
        const float out_center = (rect_right(layout.cover) + rect_right(mark)) * 0.5f;
        draw_pixel_icon(batch, book.marks[i].icon, ui_rect{glm::vec2(out_center, mark.center.y), icon_half});
    }
    draw_overlay_quad(batch, layout.cover.center + glm::vec2(0.02f, -0.025f), layout.cover.half_size, glm::vec3(0.0f), 0.35f);
    draw_overlay_quad(batch, layout.cover.center, layout.cover.half_size, cover_color, 1.0f);
    const bool shut = layout.left_page.half_size.x <= 0.0f;
    if (shut) {
        return;  // the cover is all there is to see
    }
    draw_overlay_quad(batch, layout.right_page.center, layout.right_page.half_size, paper_color, 1.0f);
    draw_overlay_quad(batch, layout.left_page.center, layout.left_page.half_size, paper_color, 1.0f);
    const glm::vec2 spine(0.004f, page_half_height);
    draw_overlay_quad(batch, glm::vec2(spine_x, layout.right_page.center.y), spine, rule_color, 1.0f);
    if (!lies_open) {
        return;
    }
    // A dog-ear in each outer corner, where the page is turned.
    for (const ui_rect& turn : {corner(layout.left_page, true), corner(layout.right_page, false)}) {
        const float x = turn.center.x < spine_x ? rect_left(turn) + dog_ear.x : rect_right(turn) - dog_ear.x;
        draw_overlay_quad(batch, glm::vec2(x, rect_bottom(turn) + dog_ear.y), dog_ear, corner_color, 1.0f);
    }
    draw_page(batch, text, book.left, layout.left_page);
    draw_page(batch, text, book.right, layout.right_page);
    draw_tooltips(batch, text, book, layout);
}
