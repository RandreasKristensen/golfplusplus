#include "core/titles.h"

#include "game/text_ids.h"

#include <optional>

std::string title_words(const text_assets& text, const achievement_catalog& catalog,
                        const std::map<std::string, std::string>& course_names, const std::string& title) {
    const std::optional<earned_achievement> earned = title.empty() ? std::nullopt : find_earned(catalog, title);
    if (!earned || earned->definition->title == title_place::none) {
        return {};
    }
    const auto course = course_names.find(earned->course_id);
    const std::string course_name = course != course_names.end() ? course->second : earned->course_id;
    return format_text(text, ("title." + earned->definition->id).c_str(), {{"course", course_name}});
}

std::string titled_name(const text_assets& text, const achievement_catalog& catalog,
                        const std::map<std::string, std::string>& course_names, const std::string& name,
                        const std::string& title) {
    const std::string words = title_words(text, catalog, course_names, title);
    if (words.empty()) {
        return name;
    }
    const title_place place = find_earned(catalog, title)->definition->title;
    const char* pattern = place == title_place::before ? text_title_before
        : place == title_place::joined                 ? text_title_joined
                                                       : text_title_after;
    return format_text(text, pattern, {{"title", words}, {"name", name}});
}
