#pragma once
// Online F greeting intents and current paired presentation. Offline has no
// social partner or progress path. Pending commands never predict an animation.
// F on a golfer offers them a dap; F on one whose offer to me stands accepts it.
// Only an accepted pair holds anyone's walking: an offer never does.
#include "game/game_state.h"
const room_dap* active_dap(const game_state& state, std::uint64_t account);
// `asker`'s offer to me, while it stands.
const room_dap_offer* dap_offer_to_me(const game_state& state, std::uint64_t asker);
bool dap_available(const game_state& state, std::uint64_t target);
void request_dap(game_state& state, std::uint64_t target);
void reconcile_dap(game_state& state);
bool dap_holds_movement(const game_state& state);
// Each pair's slap, once, from where the palms meet, while they are held
// together on the server clock: a pair seen only after that stays silent.
void sound_daps(game_state& state);
