#pragma once

// All static content, loaded once at startup. Fails as a whole: the game does
// not run with partial content.

#include "game/achievements.h"
#include "game/club_definition.h"
#include "game/hub_definition.h"
#include "game/prop_loader.h"
#include "game/course_definition.h"
#include "game/effect_catalog.h"
#include "game/game_tuning.h"
#include "game/item_catalog.h"
#include "game/loadout.h"
#include "game/pixel_icon.h"
#include "game/reward_rules.h"
#include "game/settings.h"
#include "game/skill_catalog.h"

#include <optional>
#include <cstdint>
#include <string>
#include <vector>

struct game_content {
    std::string asset_root;
    std::uint64_t content_hash = 0;
    game_tuning tuning;
    prop_catalog hub_props;
    std::vector<club_definition> clubs;      // the club items, in bag order
    hub_definition hub;
    std::vector<course_definition> courses;  // sorted by file name
    skill_catalog skills;
    pixel_icon_catalog icons;  // every skill's icon among them
    achievement_catalog achievements;
    reward_rules rewards;
    item_catalog items;
    effect_catalog effects;  // the event effects (game/effect_catalog.h)
    loadout default_loadout;  // fits `items`
    std::vector<setting_definition> settings;  // settings screen order
};

struct game_content_load_result {
    std::optional<game_content> content;
    std::string error;  // what is missing, when content is nullopt
};

game_content_load_result load_game_content(const std::string& asset_root);
