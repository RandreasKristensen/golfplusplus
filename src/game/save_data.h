#pragma once

// The offline save (one JSON file per slot). Online progress never goes here.
// Every change to this shape bumps current_save_version and adds a step to
// migrate_save_data.

#include "game/fallen_body.h"
#include "game/golfer.h"
#include "game/loadout.h"
#include "game/progression.h"
#include "game/statistics.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

inline constexpr int current_save_version = 11;

struct repeatable_collectible_state {
    int claim_count = 0;
    // save_data::holes_completed when last claimed; nullopt when never claimed
    // (or claimed before save version 6, which had no hole counter).
    std::optional<int> claimed_at_holes_completed;
};

struct save_data {
    int version = current_save_version;
    std::vector<std::string> completed_course_ids;
    // Holes finished over the save's lifetime; the clock for collectible cooldowns.
    int holes_completed = 0;
    skill_progression skills;  // uncapped XP (v9); older saves read as they are
    std::vector<std::string> collected_ids;
    std::map<std::string, repeatable_collectible_state> repeatable_collectibles;
    std::vector<std::string> world_flags;
    // What is equipped (v7); a slot left empty, or naming no item of its
    // kind, takes the default when the game starts (fitted_loadout).
    loadout equipped;
    // The golfer's natural shape (v8), picked before the save's first round.
    std::optional<natural_shape> natural;
    // My body, or bodies, lying where I was knocked out (v10), each in its
    // place and until its real-time expiry: dropped once expired.
    std::vector<fallen_body> bodies;
    // Offline's own statistics, achievements earned, the title worn and the
    // rounds played (v11;
    // game/statistics.h, game/achievements.h). Empty title: none.
    golfer_statistics statistics;
    std::vector<std::string> achievements;
    std::string title;
    std::vector<played_round> rounds;  // every round played, oldest first (v11)
};

save_data migrate_save_data(save_data save);
// Parses any version and migrates it. nullopt for invalid JSON or a version
// newer than current_save_version (never downgrade a newer save).
std::optional<save_data> parse_save_data(const std::string& text);
std::string save_data_to_json(const save_data& save);
