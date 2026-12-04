#include "game/achievements.h"

#include "game/json_util.h"

#include <algorithm>

namespace {
std::optional<achievement_kind> kind_from_name(const std::string& name) {
    if (name == "statistic") {
        return achievement_kind::statistic;
    }
    if (name == "round_strokes") {
        return achievement_kind::round_strokes;
    }
    if (name == "course_under_par") {
        return achievement_kind::course_under_par;
    }
    if (name == "skill_level") {
        return achievement_kind::skill_level;
    }
    if (name == "release_stage") {
        return achievement_kind::release_stage;
    }
    return std::nullopt;
}

std::optional<title_place> title_from_name(const std::string& name) {
    if (name == "before") {
        return title_place::before;
    }
    if (name == "after") {
        return title_place::after;
    }
    if (name == "joined") {
        return title_place::joined;
    }
    return std::nullopt;
}

std::optional<achievement_definition> achievement_from_json(const json& value) {
    const std::optional<std::string> id = json_string(value, "id");
    const std::optional<achievement_kind> kind = kind_from_name(json_string(value, "kind").value_or(""));
    if (!id || id->empty() || id->find(':') != std::string::npos || !kind) {
        return std::nullopt;
    }
    achievement_definition definition;
    definition.id = *id;
    definition.kind = *kind;
    if (const std::optional<std::string> title = json_string(value, "title")) {
        const std::optional<title_place> place = title_from_name(*title);
        if (!place) {
            return std::nullopt;
        }
        definition.title = *place;
    }
    switch (*kind) {
    case achievement_kind::statistic: {
        definition.statistic = json_string(value, "statistic").value_or("");
        const auto at_least = value.find("at_least");
        const std::optional<std::int64_t> threshold = at_least != value.end() ? json_int64(*at_least) : std::nullopt;
        if (!known_statistic(definition.statistic) || !threshold || *threshold <= 0) {
            return std::nullopt;
        }
        definition.at_least = *threshold;
        break;
    }
    case achievement_kind::round_strokes:
        definition.round_holes = json_int(value, "round_holes").value_or(0);
        definition.round_at_most = json_int(value, "at_most").value_or(0);
        if (definition.round_holes <= 0 || definition.round_at_most < definition.round_holes) {
            return std::nullopt;
        }
        break;
    case achievement_kind::course_under_par:
        break;
    case achievement_kind::skill_level:
        definition.at_least = json_int(value, "at_least").value_or(0);
        definition.skills = json_string_array(value, "skills");
        if (definition.at_least <= 1) {
            return std::nullopt;
        }
        break;
    case achievement_kind::release_stage:
        definition.stage = json_string(value, "stage").value_or("");
        if (definition.stage.empty()) {
            return std::nullopt;
        }
        break;
    }
    return definition;
}

bool has(const std::vector<std::string>& earned, const std::string& id) {
    return std::find(earned.begin(), earned.end(), id) != earned.end();
}

void earn(std::vector<std::string>& earned, const std::string& id) {
    if (!has(earned, id)) {
        earned.push_back(id);
    }
}
}

std::optional<achievement_catalog> parse_achievement_catalog_from_text(const std::string& text) {
    const std::optional<json> root = parse_json(text);
    const json* entries = root ? json_array(*root, "achievements") : nullptr;
    const std::optional<std::string> stage = root ? json_string(*root, "release_stage") : std::nullopt;
    if (entries == nullptr || !stage || stage->empty()) {
        return std::nullopt;
    }
    achievement_catalog catalog;
    catalog.release_stage = *stage;
    for (const json& entry : *entries) {
        std::optional<achievement_definition> definition = entry.is_object() ? achievement_from_json(entry) : std::nullopt;
        if (!definition || std::any_of(catalog.achievements.begin(), catalog.achievements.end(),
                                       [&](const achievement_definition& kept) { return kept.id == definition->id; })) {
            return std::nullopt;
        }
        catalog.achievements.push_back(std::move(*definition));
    }
    return catalog;
}

std::vector<std::string> earn_achievements(const std::vector<std::string>& earned, const golfer_statistics& stats,
                                           const std::map<std::string, int>& skill_levels, const achievement_catalog& catalog) {
    std::vector<std::string> next = earned;
    for (const achievement_definition& definition : catalog.achievements) {
        switch (definition.kind) {
        case achievement_kind::statistic:
            if (statistic_value(stats, definition.statistic) >= definition.at_least) {
                earn(next, definition.id);
            }
            break;
        case achievement_kind::round_strokes:
            for (const auto& [course_id, record] : stats.courses) {
                if (record.best_round && record.round_holes == definition.round_holes &&
                    *record.best_round <= definition.round_at_most) {
                    earn(next, definition.id);
                }
            }
            break;
        case achievement_kind::course_under_par:
            for (const auto& [course_id, record] : stats.courses) {
                if (record.best_round && *record.best_round < record.best_round_par) {
                    earn(next, definition.id + ":" + course_id);
                }
            }
            break;
        case achievement_kind::skill_level:
            for (const auto& [skill_id, level] : skill_levels) {
                const bool counts = definition.skills.empty() || has(definition.skills, skill_id);
                if (counts && level >= definition.at_least) {
                    earn(next, definition.id);
                }
            }
            break;
        case achievement_kind::release_stage:
            break;
        }
    }
    return next;
}

std::vector<std::string> earn_stage_achievements(const std::vector<std::string>& earned, const achievement_catalog& catalog) {
    std::vector<std::string> next = earned;
    for (const achievement_definition& definition : catalog.achievements) {
        if (definition.kind == achievement_kind::release_stage && definition.stage == catalog.release_stage) {
            earn(next, definition.id);
        }
    }
    return next;
}

std::optional<earned_achievement> find_earned(const achievement_catalog& catalog, const std::string& earned_id) {
    const std::size_t colon = earned_id.find(':');
    const std::string id = earned_id.substr(0, colon);
    for (const achievement_definition& definition : catalog.achievements) {
        if (definition.id != id) {
            continue;
        }
        const bool per_course = definition.kind == achievement_kind::course_under_par;
        if (per_course != (colon != std::string::npos)) {
            return std::nullopt;
        }
        return earned_achievement{&definition, per_course ? earned_id.substr(colon + 1) : std::string()};
    }
    return std::nullopt;
}

std::vector<std::string> earned_titles(const achievement_catalog& catalog, const std::vector<std::string>& earned) {
    std::vector<std::string> titles;
    for (const achievement_definition& definition : catalog.achievements) {
        if (definition.title == title_place::none) {
            continue;
        }
        for (const std::string& id : earned) {
            const std::optional<earned_achievement> found = find_earned(catalog, id);
            if (found && found->definition == &definition) {
                titles.push_back(id);
            }
        }
    }
    return titles;
}
