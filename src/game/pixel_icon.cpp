#include "game/pixel_icon.h"

#include "game/json_util.h"

std::optional<pixel_icon> parse_pixel_icon_from_text(const std::string& text) {
    const std::optional<json> root = parse_json(text);
    const json* colors = root ? json_object(*root, "colors") : nullptr;
    const std::optional<std::string> about = root ? json_string(*root, "about") : std::nullopt;
    const std::optional<bool> ai_generated = root ? json_bool(*root, "ai_generated") : std::nullopt;
    if (colors == nullptr || !about || !ai_generated) {
        return std::nullopt;
    }
    pixel_icon icon{*about, *ai_generated, json_string_array(*root, "rows"), {}};
    for (auto it = colors->begin(); it != colors->end(); ++it) {
        const std::optional<glm::vec3> color = json_vec3(it.value());
        if (it.key().size() != 1 || it.key()[0] == '.' || !color) {
            return std::nullopt;
        }
        icon.colors[it.key()[0]] = *color;
    }
    if (icon.rows.empty() || icon.rows.front().empty()) {
        return std::nullopt;
    }
    for (const std::string& row : icon.rows) {
        if (row.size() != icon.rows.front().size()) {
            return std::nullopt;
        }
        for (const char mark : row) {
            if (mark != '.' && icon.colors.count(mark) == 0) {
                return std::nullopt;
            }
        }
    }
    return icon;
}

int pixel_icon_width(const pixel_icon& icon) {
    return icon.rows.empty() ? 0 : static_cast<int>(icon.rows.front().size());
}

int pixel_icon_height(const pixel_icon& icon) {
    return static_cast<int>(icon.rows.size());
}

const pixel_icon* find_pixel_icon(const pixel_icon_catalog& catalog, const std::string& id) {
    const auto found = catalog.find(id);
    return found != catalog.end() ? &found->second : nullptr;
}
