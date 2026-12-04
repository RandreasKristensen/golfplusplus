#pragma once

// Pure rules over the progress record (save_data): no game_state, no I/O.
// Offline play applies them to the local save; the server applies the same
// functions to its own copy.

#include "game/achievements.h"
#include "game/course_world_definition.h"
#include "game/effects.h"
#include "game/reward_rules.h"
#include "game/save_data.h"
#include "game/skill_catalog.h"

#include <cstdint>
#include <string>
#include <vector>

struct awarded_xp {
    std::string skill_id;
    std::int64_t xp = 0;
};

struct progress_update {
    save_data progress;
    std::vector<awarded_xp> awarded;
};

// What changes the XP earned now: the item effects running (game/effects.h),
// at `now_ms` on the shared clock. Every XP award goes through them.
struct xp_effects {
    std::vector<active_effect> effects;
    std::int64_t now_ms = 0;
};

progress_update award_xp(const save_data& progress, const xp_reward& reward, const xp_effects& boosts);

// One struck shot: every skill the reward lists earns its XP, each through
// the effects, in one update.
progress_update award_shot_xp(const save_data& progress, const shot_xp_reward& reward, const xp_effects& boosts);

// Movement XP is earned per `rate.meters_per_xp` meters; the leftover meters
// carry over in `remainder_meters`.
struct movement_xp_update {
    progress_update update;
    float remainder_meters = 0.0f;
};
movement_xp_update award_movement_xp(const save_data& progress,
                                     const movement_xp_rate& rate,
                                     float remainder_meters,
                                     float meters,
                                     const xp_effects& boosts);

bool collectible_available(const save_data& progress, const course_world_collectible& collectible, const skill_catalog& skills);

// The rangefinder is an item (game/rangefinder.h); everything is unlocked today.
bool owns_rangefinder(const save_data& progress);

struct claim_update {
    bool claimed = false;  // false when the collectible is not available
    progress_update update;
};
claim_update claim_collectible(const save_data& progress, const course_world_collectible& collectible, const skill_catalog& skills,
                               const xp_effects& boosts);

// Advances the hole counter that collectible cooldowns use.
save_data apply_hole_completed(const save_data& progress);
save_data apply_course_completed(const save_data& progress, const std::string& course_id);

// Statistics (game/statistics.h) and what they earn (game/achievements.h):
// a scored hole holed, the round its card finished, or `amount` more of
// statistic `id`. Achievements are earned from the statistics after each.
save_data apply_hole_statistics(const save_data& progress, const finished_hole& hole, const achievement_catalog& achievements);
save_data apply_round_statistics(const save_data& progress, const std::string& course_id, const round_state& round,
                                 const std::vector<int>& pars, const achievement_catalog& achievements);
save_data apply_statistic(const save_data& progress, const std::string& id, std::int64_t amount,
                          const achievement_catalog& achievements);
// Every achievement `progress` now meets, its skills' levels included: after XP.
save_data apply_achievements(const save_data& progress, const skill_catalog& skills, const achievement_catalog& achievements);
