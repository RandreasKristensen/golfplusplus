#include "game/mode_dispatch.h"
#include "game/bag_sync.h"

#include "game/motion_sync.h"
#include "game/content_files.h"
#include "game/hub_flow.h"
#include "game/hole_sign.h"

#include "game/progress_rules.h"
#include "game/progression.h"
#include "game/remote_players.h"
#include "game/round_state.h"
#include "game/statistics.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace {
void queue_xp_drop(game_state& state, const std::string& skill_id, const std::int64_t xp) {
    state.xp_drops.push_back(xp_drop{skill_id, xp, 0.0f});
}

// Shows gains as XP drops; gains below min_visible_xp are pooled per skill
// until they add up to a visible drop.
void show_awarded_xp(game_state& state, const std::vector<awarded_xp>& awarded) {
    const int min_visible = state.tuning.xp_drops.min_visible_xp;
    for (const awarded_xp& gain : awarded) {
        std::int64_t& pending = state.pending_xp_drop_amounts[gain.skill_id];
        pending += gain.xp;
        if (pending >= min_visible) {
            queue_xp_drop(state, gain.skill_id, pending);
            pending = 0;
        }
    }
}

void apply_progress_update(game_state& state, const progress_update& update) {
    state.save = apply_achievements(update.progress, state.skills, state.achievements);
    show_awarded_xp(state, update.awarded);
}

// Adds XP to the offline save and shows it as an XP drop.
void award_skill_xp(game_state& state, const xp_reward& reward) {
    apply_progress_update(state, award_xp(state.save, reward, current_xp_effects(state)));
}

// After the steps taken so far, which the server plays first.
void push_command(game_state& state, net_command command) {
    send_steps(state);
    state.net_commands.push_back(std::move(command));
}

// Online: pushes a command of `type` with no fields. Offline: nothing.
void push_online_command(game_state& state, const net_command_type type) {
    if (is_online(state)) {
        net_command command;
        command.type = type;
        push_command(state, std::move(command));
    }
}
}

bool is_online(const game_state& state) {
    return state.play == play_mode::online;
}

const save_data& active_progress(const game_state& state) {
    return is_online(state) ? state.online.progress : state.save;
}

golfer_profile my_golfer(const game_state& state) {
    golfer_profile golfer;
    golfer.levels = skill_levels(state.skills, active_progress(state).skills);
    golfer.hand = state.hand;
    if (!is_online(state) && state.save.natural) {
        golfer.natural = *state.save.natural;
    }
    if (is_online(state) && state.online.golfer) {
        golfer.natural = natural_shape_from_index(state.online.golfer->natural).value_or(natural_shape::neutral);
    }
    golfer.spread_scale = effective_value(1.0f, effect_target_shot_spread, current_effects(state), shot_unix_ms(state));
    golfer.club_speed_scale =
        effective_value(1.0f, effect_target_shot_club_speed, current_effects(state), shot_unix_ms(state));
    return golfer;
}

bool natural_shape_picked(const game_state& state) {
    if (!is_online(state)) {
        return state.save.natural.has_value();
    }
    // Picked once my row has it, or once I have sent it and wait for the row.
    const std::optional<golfer_row>& me = state.online.golfer;
    return !me || natural_shape_from_index(me->natural).has_value() ||
        (state.golfer_sent && natural_shape_from_index(state.golfer_sent->natural).has_value());
}

void record_natural_shape(game_state& state, const natural_shape shape) {
    if (!is_online(state)) {
        state.save.natural = shape;
        return;
    }
    net_command command;
    command.type = net_command_type::set_golfer;
    command.golfer = golfer_row{state.hand, static_cast<std::uint8_t>(natural_shape_index(shape)), state.favourite_colour,
                                my_title(state)};
    state.golfer_sent = command.golfer;
    push_command(state, std::move(command));
}

std::vector<played_round> round_history(const game_state& state) {
    if (!is_online(state)) {
        return std::vector<played_round>(state.save.rounds.rbegin(), state.save.rounds.rend());
    }
    std::vector<played_round> rounds;
    for (auto it = state.online.history.rbegin(); it != state.online.history.rend(); ++it) {
        rounds.push_back(it->second);
    }
    return rounds;
}

bool more_round_history(const game_state& state) {
    const online_view& online = state.online;
    if (!is_online(state) || online.history_answered != online.history_request) {
        return is_online(state);
    }
    const std::uint64_t before = online.history_before;
    const auto in_page = std::count_if(online.history.begin(), online.history.end(), [before](const auto& entry) {
        return before == 0 || entry.first < before;
    });
    return in_page >= std::max(1, state.tuning.server.history_page_rounds);
}

void request_round_history(game_state& state, const bool newest) {
    online_view& online = state.online;
    if (!is_online(state) || online.history_answered != online.history_request) {
        return;
    }
    const std::uint64_t before = newest || online.history.empty() ? 0 : online.history.begin()->first;
    if (!newest && (before == online.history_before && online.history_request != 0)) {
        return;  // that page is the one read
    }
    net_command command;
    command.type = net_command_type::open_round_history;
    command.before_id = before;
    command.request_id = ++online.history_request;
    push_command(state, std::move(command));
}

std::string my_title(const game_state& state) {
    if (!is_online(state)) {
        return state.save.title;
    }
    return state.online.golfer ? state.online.golfer->title : std::string();
}

void record_title(game_state& state, const std::string& title) {
    if (!is_online(state)) {
        state.save.title = title;
        state.save_requested = true;
        return;
    }
    const std::optional<golfer_row>& me = state.online.golfer;
    if (!me) {
        return;
    }
    net_command command;
    command.type = net_command_type::set_golfer;
    command.golfer = golfer_row{state.hand, me->natural, state.favourite_colour, title};
    state.golfer_sent = command.golfer;
    push_command(state, std::move(command));
}

void sync_golfer(game_state& state) {
    // Not before my row has my natural shot: sending it unset would wipe the
    // shot I picked; picking it sends my hand and colour with it.
    const std::optional<golfer_row>& me = state.online.golfer;
    if (!is_online(state) || !me || !natural_shape_from_index(me->natural)) {
        return;
    }
    const golfer_row wanted{state.hand, me->natural, state.favourite_colour, me->title};
    if (wanted == *me || state.golfer_sent == wanted) {
        return;
    }
    net_command command;
    command.type = net_command_type::set_golfer;
    command.golfer = wanted;
    state.golfer_sent = wanted;
    push_command(state, std::move(command));
}

std::uint64_t next_shot_seed(const game_state& state) {
    return round_shot_seed(state.round_seed, state.shots_hit);
}

void record_shot(game_state& state, const shot_setup& setup) {
    if (!is_online(state)) {
        if (state.place.rules.shot_xp && state.ball && state.ball->kind == ball_kind::scored) {
            apply_progress_update(state, award_shot_xp(state.save, state.rewards.shot, current_xp_effects(state)));
        }
        return;
    }
    net_command command;
    command.type = net_command_type::take_shot;
    command.shot = setup;
    command.stroke = state.ball ? state.ball->strokes + 1 : 0;
    for (std::size_t hole = 0; hole < state.flags_in.size(); ++hole) {
        if (!state.flags_in[hole]) {
            command.flags_out.push_back(static_cast<int>(hole));
        }
    }
    push_command(state, std::move(command));
}

void record_flag(game_state& state, const std::size_t hole, const bool out) {
    if (!is_online(state)) {
        if (hole < state.flags_in.size()) {
            state.flags_in[hole] = !out;
        }
        return;
    }
    net_command command;
    command.type = net_command_type::set_flag;
    command.hole_index = hole;
    command.flag_out = out;
    push_command(state, std::move(command));
}

void record_god_strike(game_state& state, const bool knock_out) {
    net_command command;
    command.type = net_command_type::god_strike;
    command.knock_out = knock_out;
    push_command(state, std::move(command));
}

void record_bag_moved(game_state& state) {
    if (!is_online(state)) {
        return;
    }
    net_command command;
    command.type = net_command_type::place_bag;
    command.bag = state.bag;
    push_command(state, std::move(command));
    expect_bag_move(state);
}

void record_club_taken(game_state& state, const std::string& club_id) {
    if (!is_online(state)) {
        return;
    }
    net_command command;
    command.type = net_command_type::take_club;
    command.club_id = club_id;
    push_command(state, std::move(command));
    expect_club_taken(state, club_id);
}

void record_item_use(game_state& state, const item_definition& item) {
    if (is_online(state)) {
        net_command command;
        command.type = net_command_type::use_item;
        command.item_id = item.id;
        push_command(state, std::move(command));
        return;
    }
    if (item.use && item.use->xp_per_use) {
        award_skill_xp(state, *item.use->xp_per_use);
    }
    const std::int64_t now = shot_unix_ms(state);
    state.effects = effects_after_use(running_effects(state.effects, now), item, now);
}

loadout equipped_loadout(const game_state& state) {
    if (!is_online(state)) {
        return fitted_loadout(state.save.equipped, state.default_loadout, state.items);
    }
    const auto mine = state.online.loadouts.find(state.online.account_id);
    return mine != state.online.loadouts.end() ? fitted_loadout(mine->second, state.default_loadout, state.items)
                                               : state.default_loadout;
}

std::vector<active_effect> current_effects(const game_state& state) {
    std::vector<active_effect> effects = equipped_effects(equipped_loadout(state), state.items);
    const std::vector<active_effect>& timed = is_online(state) ? state.online.effects : state.effects;
    effects.insert(effects.end(), timed.begin(), timed.end());
    return effects;
}

xp_effects current_xp_effects(const game_state& state) {
    return xp_effects{current_effects(state), shot_unix_ms(state)};
}

void record_movement(game_state& state, const movement_xp_rate& rate, float& pending_meters, const float meters) {
    if (course_warmup(state)) { return; }
    if (is_online(state) || meters <= 0.0f) {
        return;
    }
    const movement_xp_update update = award_movement_xp(state.save, rate, pending_meters, meters, current_xp_effects(state));
    pending_meters = update.remainder_meters;
    apply_progress_update(state, update.update);
}

void record_collectible_claim(game_state& state, const course_world_collectible& collectible) {
    if (!is_online(state)) {
        apply_progress_update(state, claim_collectible(state.save, collectible, state.skills, current_xp_effects(state)).update);
        return;
    }
    net_command command;
    command.type = net_command_type::claim_collectible;
    command.collectible_id = collectible.id;
    push_command(state, std::move(command));
    state.online.pending_claims.push_back(collectible.id);
}

void record_tee_up(game_state& state, const std::size_t hole_index, const bool give_up) {
    if (!is_online(state)) {
        return;
    }
    net_command command;
    command.type = net_command_type::tee_up;
    command.hole_index = hole_index;
    command.give_up = give_up;
    push_command(state, std::move(command));
}

void record_ball_picked_up(game_state& state) {
    push_online_command(state, net_command_type::pick_up_ball);
}

void record_hole_given_up(game_state& state) {
    push_online_command(state, net_command_type::give_up_hole);
}

void record_cart_boarded(game_state& state, const std::uint64_t owner) {
    if (!is_online(state)) {
        return;
    }
    net_command command;
    command.type = net_command_type::board_cart;
    command.cart_owner = owner;
    push_command(state, std::move(command));
}

void record_cart_left(game_state& state) {
    push_online_command(state, net_command_type::leave_cart);
}

void record_cart_righted(game_state& state, const std::uint64_t owner) {
    if (!is_online(state)) {
        return;
    }
    net_command command;
    command.type = net_command_type::right_cart;
    command.cart_owner = owner != 0 ? owner : state.online.account_id;
    push_command(state, std::move(command));
}

void request_leave_group(game_state& state) {
    net_command command;
    command.type = net_command_type::leave_group;
    request_tee_action(state, std::move(command));
}

std::int64_t shared_unix_ms(const game_state& state, const std::int64_t local_unix_ms) {
    constexpr std::int64_t microseconds_per_millisecond = 1000;
    return is_online(state) && state.online.server_now != 0 ? state.online.server_now / microseconds_per_millisecond
                                                            : local_unix_ms;
}

const room_player* my_room_player(const game_state& state) {
    const auto me = state.online.players.find(state.online.account_id);
    return me != state.online.players.end() ? &me->second : nullptr;
}

std::int64_t shot_unix_ms(const game_state& state) {
    return shared_unix_ms(state, state.local_unix_ms);
}

weather_state course_weather_at(const game_state& state, const std::int64_t unix_ms) {
    if (!is_online(state) && state.weather_override) {
        return *state.weather_override;
    }
    const game_tuning& tuning = state.tuning;
    return weather_at(tuning.weather, tuning.wind, tuning.sky_clock, state.place, unix_ms);
}

void record_hole_completed(game_state& state) {
    if (is_online(state)) {
        return;
    }
    state.save = apply_hole_completed(state.save);
    if (state.ball && state.ball->hole && *state.ball->hole < state.holes.size() &&
        *state.ball->hole < state.course_holes.size()) {
        const std::size_t hole = *state.ball->hole;
        const float length = polyline_length(line_of_play(state.course_holes[hole])) * state.tuning.scale.meters_per_world_unit;
        state.save = apply_hole_statistics(
            state.save,
            finished_hole{state.place.id, state.holes[hole].par, state.ball->strokes, static_cast<int>(std::lround(length)),
                          state.ball->tally},
            state.achievements);
        const std::size_t index = state.history_round.value_or(state.save.rounds.size());
        state.save.rounds =
            score_history_hole(state.save.rounds, index, state.place.id, state.holes.size(), hole, state.ball->strokes);
        state.history_round = index;
    }
    if ((state.round && round_finished(*state.round))) {
        state.save = apply_course_completed(state.save, state.place.id);
        std::vector<int> pars;
        for (const course_hole& hole : state.holes) {
            pars.push_back(hole.par);
        }
        state.save = apply_round_statistics(state.save, state.place.id, *state.round, pars, state.achievements);
    }
    state.save_requested = true;
}

void record_distance(game_state& state, const char* statistic, const float meters) {
    if (is_online(state) || course_warmup(state) || meters <= 0.0f) {
        return;
    }
    float& pending = state.statistic_meters_pending[statistic];
    const counted_meters counted = whole_meters(pending, meters);
    pending = counted.pending;
    if (counted.whole > 0) {
        state.save = apply_statistic(state.save, statistic, counted.whole, state.achievements);
    }
}

void record_cart_overturned(game_state& state) {
    const cart_condition condition = state.cart.motion.condition;
    if (!is_online(state) && cart_tipped(condition)) {
        state.save = apply_statistic(state.save, stat_carts_tipped, 1, state.achievements);
    }
}

void record_shot_played(game_state& state, const ball_lie lie, const glm::vec3& from, const shot_result& result) {
    if (is_online(state) || !state.place.rules.scored || !state.ball || !state.ball->hole ||
        state.ball->kind != ball_kind::scored || *state.ball->hole >= state.holes.size()) {
        return;
    }
    my_ball& ball = *state.ball;
    tallied_shot shot;
    shot.par = state.holes[*ball.hole].par;
    shot.strokes_before = ball.strokes;
    shot.strokes_after = ball.strokes + 1 + result.penalty_strokes;
    shot.from = lie;
    shot.rest = lie_at(state.area, result.rest_position);
    shot.holed = result.holed;
    shot.lost = result.lost;
    shot.meters = horizontal_distance(from, result.rest_position) * state.tuning.scale.meters_per_world_unit;
    ball.tally = tally_shot(ball.tally, shot);
}

namespace {
// Whether `progress` shows `collectible_id` claimed since `before`.
bool newly_claimed(const save_data& before, const save_data& progress, const std::string& collectible_id) {
    const auto has = [&collectible_id](const std::vector<std::string>& ids) {
        return std::find(ids.begin(), ids.end(), collectible_id) != ids.end();
    };
    if (has(progress.collected_ids) && !has(before.collected_ids)) {
        return true;
    }
    const auto now = progress.repeatable_collectibles.find(collectible_id);
    if (now == progress.repeatable_collectibles.end()) {
        return false;
    }
    const auto was = before.repeatable_collectibles.find(collectible_id);
    const int claimed_before = was == before.repeatable_collectibles.end() ? 0 : was->second.claim_count;
    return now->second.claim_count > claimed_before;
}
}

void receive_online_progress(game_state& state, const save_data& progress) {
    std::vector<awarded_xp> gained;
    for (const auto& [skill_id, skill] : progress.skills) {
        const std::int64_t gain = skill.xp - skill_xp(state.online.progress.skills, skill_id);
        if (gain > 0 && state.online.progress_received) {
            gained.push_back(awarded_xp{skill_id, gain});
        }
    }
    // A claim stays pending until its own answer: here, the collectible
    // showing up claimed (other progress, movement XP say, comes meanwhile).
    std::vector<std::string>& pending = state.online.pending_claims;
    pending.erase(std::remove_if(pending.begin(), pending.end(),
                                 [&](const std::string& id) { return newly_claimed(state.online.progress, progress, id); }),
                  pending.end());
    state.online.progress = progress;
    state.online.progress_received = true;
    show_awarded_xp(state, gained);
}

const std::optional<tee_reservation_info>& active_booking(const game_state& state) {
    return is_online(state) ? state.online.reservation : state.offline_booking;
}

bool request_tee_action(game_state& state, net_command command) {
    if (!is_online(state)) {
        if (command.type == net_command_type::book_tee) {
            for (const auto& course : load_courses(state.asset_root).value.value_or(std::vector<course_definition>{})) {
                if (course.id == command.course_id) {
                    tee_reservation_info choice; choice.course_id = course.id;
                    choice.takes_cart = command.takes_cart && course.carts;
                    state.offline_booking = choice; return false;
                }
            }
        } else if (command.type == net_command_type::cancel_tee) {
            state.offline_booking.reset();
        }
        return false;
    }
    if (!state.online.room_ready || !state.online.room) { return false; }
    command.room_id = state.online.room->room_id;
    command.reservation_id = state.online.reservation ? state.online.reservation->reservation_id : 0;
    push_command(state, std::move(command));
    return true;
}
