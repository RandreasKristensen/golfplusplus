#pragma once
// Paired dap availability and clock boundaries, shared by client and server.
// Accepted positions only; no client pose or frame dt decides an award.
// A dap is offered, then accepted by its target: only an accepted offer
// starts a pair, holds walking or pays.
#include "game/net_types.h"
#include "game/game_tuning.h"
#include <string>
struct dap_participant {
    std::uint64_t account = 0;
    std::uint64_t room = 0;
    glm::vec3 position{0.0f};
    motion_mode mode = motion_mode::idle;
    bool busy = false;
};
std::string dap_award_key(std::uint64_t pair_id, std::uint64_t golfer_id);
bool dap_running(std::int64_t started_at, std::int64_t now, const dap_tuning& tuning);
// When the pair's palms meet (server UTC microseconds), and where: midway
// between them at the hands' height. The pose and the slap's sound share it.
std::int64_t dap_contact_at(std::int64_t started_at, const dap_tuning& tuning);
glm::vec3 dap_contact_point(const room_dap& pair, const game_tuning& tuning);
// `caller` asks or answers `other`: a busy other is refused as busy, at once.
std::string check_dap(const dap_participant& caller, const dap_participant& other,
    const game_tuning& tuning);
std::int64_t dap_offer_expiry(std::int64_t now, const dap_tuning& tuning);
bool dap_offer_open(const room_dap_offer& offer, std::int64_t now);
// The target answering `offer` now: the offer still stands for them, then
// both are checked again as for a fresh offer.
std::string check_dap_accept(const room_dap_offer& offer, const dap_participant& target,
    const dap_participant& asker, std::int64_t now, const game_tuning& tuning);
