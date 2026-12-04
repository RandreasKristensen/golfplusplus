#pragma once

// Small pixel pictures as data (assets/interface/icons/pixel/<id>.json): rows
// of characters, each naming a colour, '.' clear. The skills' icons (a
// skill's `icon`) and the book's bookmarks. `ai_generated` says who drew it,
// for the store's disclosure (docs/content_rules.md).

#include <map>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

inline constexpr const char* pixel_icons_path = "interface/icons/pixel";

struct pixel_icon {
    std::string about;  // what it shows
    bool ai_generated = false;
    std::vector<std::string> rows;  // top first, all as wide
    std::map<char, glm::vec3> colors;
};

using pixel_icon_catalog = std::map<std::string, pixel_icon>;  // by file name without .json

// nullopt without rows of one width, or with a character other than '.'
// that has no colour.
std::optional<pixel_icon> parse_pixel_icon_from_text(const std::string& text);

int pixel_icon_width(const pixel_icon& icon);
int pixel_icon_height(const pixel_icon& icon);

// nullptr for an id the catalog does not hold.
const pixel_icon* find_pixel_icon(const pixel_icon_catalog& catalog, const std::string& id);
