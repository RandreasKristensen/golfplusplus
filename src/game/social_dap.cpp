#include "game/social_dap.h"
#include "game/dap_rules.h"
#include "game/mode_dispatch.h"
#include "game/motion_sync.h"
#include "game/world_sounds.h"
namespace {
const room_dap_offer* open_offer(const game_state& state, const std::uint64_t asker, const std::uint64_t target) {
    const auto offer = state.online.dap_offers.find(asker);
    return offer != state.online.dap_offers.end() && offer->second.target == target &&
        dap_offer_open(offer->second, state.online.server_now) ? &offer->second : nullptr;
}
}
const room_dap* active_dap(const game_state& state, const std::uint64_t account) {
    if (!is_online(state) || !state.online.room_ready || !state.hub_flow.travel_course.empty()) { return nullptr; }
    for (const auto& [id, row] : state.online.daps) {
        if ((row.first == account || row.second == account) && state.online.players.count(row.first) &&
            state.online.players.count(row.second) && dap_running(row.started_at, state.online.server_now, state.tuning.dap)) { return &row; }
    }
    return nullptr;
}
const room_dap_offer* dap_offer_to_me(const game_state& state, const std::uint64_t asker) {
    return is_online(state) && state.online.room_ready ? open_offer(state, asker, state.online.account_id) : nullptr;
}
bool dap_available(const game_state& state, const std::uint64_t target) {
    if (!is_online(state) || !state.online.room_ready || !state.online.room || state.mode != game_mode::walking ||
        !on_foot(state) || state.shot || state.handling || state.picker || state.smoking || state.drinking ||
        !state.player.vertical.grounded || state.crouch > 0.0f || state.dap_pending ||
        state.hub_flow.screen != hub_screen::none || state.hub_flow.ball_request || !state.hub_flow.travel_course.empty() ||
        active_dap(state, state.online.account_id) || active_dap(state, target)) { return false; }
    // My offer stands: nothing to press until they answer or it lapses.
    if (open_offer(state, state.online.account_id, target) && !dap_offer_to_me(state, target)) { return false; }
    const auto other = state.online.players.find(target);
    if (other == state.online.players.end() || !other->second.motion) { return false; }
    const auto& motion = *other->second.motion;
    return check_dap({state.online.account_id, state.online.room->room_id, state.player.position, motion_mode::walk, false},
        {target, state.online.room->room_id, motion.position, motion.mode, motion.crouched}, state.tuning).empty();
}
void request_dap(game_state& state, const std::uint64_t target) {
    if (!dap_available(state, target)) { return; }
    const bool accept = dap_offer_to_me(state, target) != nullptr;
    send_motion_now(state);
    net_command command;
    command.type = accept ? net_command_type::accept_dap : net_command_type::offer_dap;
    command.target_account = target; command.room_id = state.online.room->room_id;
    state.net_commands.push_back(command);
    state.dap_pending = dap_request{target, accept, state.online.server_now};
}
void reconcile_dap(game_state& state) {
    if (!state.dap_pending) { return; }
    const auto& pending = *state.dap_pending;
    const bool answered = pending.accept ? active_dap(state, state.online.account_id) != nullptr
                                         : open_offer(state, state.online.account_id, pending.account) != nullptr;
    if (answered || !state.online.room_ready || !state.online.players.count(pending.account) ||
        !state.hub_flow.travel_course.empty() ||
        state.online.server_now - pending.sent_at >= static_cast<std::int64_t>(state.tuning.net.max_unacked_seconds * 1000000.0f)) {
        state.dap_pending.reset();
    }
}
void sound_daps(game_state& state) {
    for (auto heard = state.daps_heard.begin(); heard != state.daps_heard.end();) {
        heard = state.online.daps.count(*heard) ? std::next(heard) : state.daps_heard.erase(heard);
    }
    const auto held = static_cast<std::int64_t>(state.tuning.dap.seconds *
        (state.tuning.dap.release_share - state.tuning.dap.contact_share) * 1000000.0f);
    for (const auto& [id, pair] : state.online.daps) {
        const std::int64_t contact = dap_contact_at(pair.started_at, state.tuning.dap);
        if (!state.daps_heard.count(id) && state.online.server_now >= contact && state.online.server_now < contact + held &&
            state.online.players.count(pair.first) && state.online.players.count(pair.second)) {
            state.daps_heard.insert(id);
            push_audio_event(state, audio_event_type::dap_slap, dap_contact_point(pair, state.tuning));
        }
    }
}
bool dap_holds_movement(const game_state& state) {
    return (state.dap_pending && state.dap_pending->accept) || active_dap(state, state.online.account_id);
}
