#include "renderer/pixel_icon_draw.h"

#include <cstddef>
#include <string>

namespace {
const glm::vec3 shadow_color(0.08f, 0.055f, 0.03f);
constexpr float shadow_alpha = 0.85f;

void draw_cells(overlay_batch& batch, const pixel_icon& icon, const glm::vec2 top_left, const glm::vec2 cell,
                const glm::vec3* only, const float alpha) {
    for (std::size_t y = 0; y < icon.rows.size(); ++y) {
        const std::string& row = icon.rows[y];
        std::size_t x = 0;
        while (x < row.size()) {
            std::size_t end = x + 1;
            while (end < row.size() && row[end] == row[x]) {
                ++end;
            }
            const auto color = icon.colors.find(row[x]);
            if (color != icon.colors.end()) {
                const float run = static_cast<float>(end - x);
                const glm::vec2 center = top_left + glm::vec2((static_cast<float>(x) + run * 0.5f) * cell.x,
                                                              -(static_cast<float>(y) + 0.5f) * cell.y);
                draw_overlay_quad(batch, center, glm::vec2(run * cell.x, cell.y) * 0.5f, only ? *only : color->second, alpha);
            }
            x = end;
        }
    }
}
}

void draw_pixel_icon(overlay_batch& batch, const pixel_icon& icon, const ui_rect& box, const float alpha, const bool shadow) {
    const int width = pixel_icon_width(icon);
    const int height = pixel_icon_height(icon);
    if (width == 0 || height == 0) {
        return;
    }
    const glm::vec2 cell = box.half_size * 2.0f / glm::vec2(static_cast<float>(width), static_cast<float>(height));
    const glm::vec2 top_left(rect_left(box), rect_top(box));
    if (shadow) {
        draw_cells(batch, icon, top_left + glm::vec2(cell.x, -cell.y), cell, &shadow_color, alpha * shadow_alpha);
    }
    draw_cells(batch, icon, top_left, cell, nullptr, alpha);
}
