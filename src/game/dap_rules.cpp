#include "game/dap_rules.h"
#include "game/server_errors.h"
#include "physics/vector_math.h"
#include <glm/geometric.hpp>
std::string dap_award_key(const std::uint64_t pair_id, const std::uint64_t golfer_id) {
    return "dap:" + std::to_string(pair_id) + ":" + std::to_string(golfer_id);
}
bool dap_running(const std::int64_t started_at, const std::int64_t now, const dap_tuning& tuning) {
    return now >= started_at && now - started_at < static_cast<std::int64_t>(tuning.seconds * 1000000.0f);
}
std::int64_t dap_contact_at(const std::int64_t started_at, const dap_tuning& tuning) {
    return started_at + static_cast<std::int64_t>(tuning.seconds * tuning.contact_share * 1000000.0f);
}
glm::vec3 dap_contact_point(const room_dap& pair, const game_tuning& tuning) {
    return (pair.first_position + pair.second_position) * 0.5f +
        world_up * (tuning.dap.hand_height_meters / tuning.scale.meters_per_world_unit);
}
std::string check_dap(const dap_participant& caller, const dap_participant& other, const game_tuning& tuning) {
    if (!caller.account || !other.account || caller.account == other.account) { return error_not_available; }
    if (!caller.room || caller.room != other.room) { return error_not_in_room; }
    const auto available = [](const dap_participant& p) {
        return !p.busy && (p.mode == motion_mode::idle || p.mode == motion_mode::walk);
    };
    if (!available(caller)) { return error_not_available; }
    if (!available(other)) { return error_dap_busy; }
    const float distance = glm::distance(caller.position, other.position) * tuning.scale.meters_per_world_unit;
    if (!std::isfinite(distance) || distance > tuning.dap.reach_meters) { return error_too_far; }
    return {};
}
std::int64_t dap_offer_expiry(const std::int64_t now, const dap_tuning& tuning) {
    return now + static_cast<std::int64_t>(tuning.offer_seconds * 1000000.0f);
}
bool dap_offer_open(const room_dap_offer& offer, const std::int64_t now) {
    return now < offer.expires_at;
}
std::string check_dap_accept(const room_dap_offer& offer, const dap_participant& target, const dap_participant& asker,
    const std::int64_t now, const game_tuning& tuning) {
    if (!dap_offer_open(offer, now) || offer.target != target.account || offer.asker != asker.account ||
        offer.room != target.room) { return error_dap_offer_gone; }
    return check_dap(target, asker, tuning);
}
