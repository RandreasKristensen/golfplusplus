#pragma once

// Achievements and the titles some give (docs/todo/statistics.md), as data
// (assets/play/progression/achievements.json). They read the statistics and
// never count on their own. Online they belong to the account and are kept
// through release, unlike the alpha's other progress. An achievement earned
// on a course is earned once per course, as "<id>:<course id>".

#include "game/statistics.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

inline constexpr const char* achievements_path = "play/progression/achievements.json";

enum class achievement_kind {
    statistic,         // a statistic at least `at_least`
    round_strokes,     // a full card of `round_holes` holes in at most `round_at_most`
    course_under_par,  // a full card under par, on each course
    skill_level,       // a skill of `skills` (any, when empty) at level `at_least`
    release_stage      // signing in to a named account while the game is at `stage`
};

// Where a title stands by the golfer's name: before or after it, or joined
// straight onto its end; none: the achievement gives none. Quotes, where a
// title has them, are in its words.
enum class title_place { none, before, after, joined };

struct achievement_definition {
    std::string id;
    achievement_kind kind = achievement_kind::statistic;
    std::string statistic;
    std::int64_t at_least = 0;
    int round_holes = 0;
    int round_at_most = 0;
    std::string stage;
    std::vector<std::string> skills;  // skill_level: the skills that count, every one when empty
    title_place title = title_place::none;  // its text is "title.<id>", given {course}
};

struct achievement_catalog {
    std::string release_stage;  // the stage the game is at now ("alpha", "beta")
    std::vector<achievement_definition> achievements;  // shown in this order
};

// nullopt on a missing or repeated id, an unknown kind, statistic or title
// place, or a threshold that cannot be met.
std::optional<achievement_catalog> parse_achievement_catalog_from_text(const std::string& text);

// `earned` with every achievement `stats` and `skill_levels` (every skill's
// level by id) now meet added, in earning order.
std::vector<std::string> earn_achievements(const std::vector<std::string>& earned, const golfer_statistics& stats,
                                           const std::map<std::string, int>& skill_levels, const achievement_catalog& catalog);
// `earned` with the achievement for signing in at the game's release stage.
std::vector<std::string> earn_stage_achievements(const std::vector<std::string>& earned, const achievement_catalog& catalog);

// An earned id read back: its definition and, for one per course, the course.
struct earned_achievement {
    const achievement_definition* definition = nullptr;
    std::string course_id;
};
std::optional<earned_achievement> find_earned(const achievement_catalog& catalog, const std::string& earned_id);

// The earned ids that give a title, in catalog order.
std::vector<std::string> earned_titles(const achievement_catalog& catalog, const std::vector<std::string>& earned);
