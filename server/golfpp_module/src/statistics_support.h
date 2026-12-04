#pragma once

// Counting what the server sees besides a holed ball: time signed in, metres
// walked and driven by its own steps, carts tipped, a scored ball's hole
// tally, and the release stage's achievement (game/statistics.h,
// game/achievements.h). Included by lib.cpp only, after store_progress.

// `amount` more of statistic `id` for the account's permanent golfer, and what it earns.
void count_statistic(ReducerContext& ctx, const std::uint64_t account, const char* id, const std::int64_t amount) {
    if (amount <= 0) {
        return;
    }
    const golfer_progress_row owner = permanent_golfer(ctx, account);
    const save_data before = load_progress(ctx, owner);
    store_statistics(ctx, owner, before, apply_statistic(before, id, amount, cached_content()->achievements));
}

// The session's time signed in so far, into hours played; it counts on from now.
void count_session_time(ReducerContext& ctx, session_row& row) {
    const std::int64_t seconds = (ctx.timestamp.micros_since_epoch() - row.signed_in_at.micros_since_epoch()) / micros_per_second;
    count_statistic(ctx, row.account_id, stat_seconds_played, seconds);
    row.signed_in_at = ctx.timestamp;
}

// A named account signed in while the game is at a release stage: that
// stage's achievement.
void earn_stage_achievement(ReducerContext& ctx, const player_row& player) {
    if (player.display_name.empty()) {
        return;
    }
    std::vector<std::string> earned;
    for (const achievement_row& row : ctx.db[achievement_account_id].filter(player.account_id)) {
        earned.push_back(row.achievement_id);
    }
    for (const std::string& id : earn_stage_achievements(earned, cached_content()->achievements)) {
        if (!contains(earned, id)) {
            ctx.db[achievement].insert(achievement_row{0, player.account_id, id, ctx.timestamp});
        }
    }
}

// Metres the server's steps walked and drove: written once
// server.distance_count_meters wait, or every whole metre when `all` (leaving).
void count_distance(ReducerContext& ctx, motion_state_row& mover, const float walked, const float driven, const bool all) {
    mover.walked_uncounted += std::max(0.0f, walked);
    mover.driven_uncounted += std::max(0.0f, driven);
    const float due = all ? 1.0f : std::max(1.0f, cached_content()->tuning.server.distance_count_meters);
    struct uncounted {
        float* meters;
        const char* statistic;
    };
    for (const uncounted& each : {uncounted{&mover.walked_uncounted, stat_walked_m}, uncounted{&mover.driven_uncounted, stat_driven_m}}) {
        if (*each.meters < due) {
            continue;
        }
        const counted_meters counted = whole_meters(0.0f, *each.meters);
        *each.meters = counted.pending;
        count_statistic(ctx, mover.account_id, each.statistic, counted.whole);
    }
}

// Hole `hole` of the booked round whose history row is `history_id` (0: its
// first hole, a new row) scored `strokes`. The row's id.
std::uint64_t score_history_hole(ReducerContext& ctx, const golfer_progress_row& owner, const std::uint64_t history_id,
                                 const server_course& course, const std::size_t hole, const int strokes) {
    std::optional<round_history_row> row = history_id != 0 ? ctx.db[round_history_id].find(history_id) : std::nullopt;
    if (!row) {
        row = ctx.db[round_history].insert(
            round_history_row{0, owner.golfer_id, course.course.id, std::vector<std::uint8_t>(course.holes.size(), 0)});
    }
    if (hole < row->strokes.size()) {
        constexpr int most_kept = 255;
        row->strokes[hole] = static_cast<std::uint8_t>(std::clamp(strokes, 0, most_kept));
        ctx.db[round_history_id].update(*row);
    }
    return row->id;
}

// The scored ball's hole tally once its shot from `from` played as `result`,
// `strokes_before` strokes on the hole before it; kept for its next shot.
hole_tally tally_after_shot(ReducerContext& ctx, const ball_row& ball, const server_course& course, const glm::vec3& from,
                            const int strokes_before, const shot_result& result) {
    hole_tally tally;
    std::optional<ball_tally_row> row = ctx.db[ball_tally_account_id].find(ball.account_id);
    if (row && row->hole == ball.hole && row->placed_at == ball.placed_at) {
        tally = hole_tally{row->fairway_hit, row->green_reached_at, row->putts, row->balls_lost, row->drive_cm, row->holed_putt_cm};
    }
    tallied_shot shot;
    shot.par = course.holes[static_cast<std::size_t>(ball.hole)].par;
    shot.strokes_before = strokes_before;
    shot.strokes_after = strokes_before + 1 + result.penalty_strokes;
    shot.from = lie_at(course.area, from);
    shot.rest = lie_at(course.area, result.rest_position);
    shot.holed = result.holed;
    shot.lost = result.lost;
    shot.meters = horizontal_distance(from, result.rest_position) * cached_content()->tuning.scale.meters_per_world_unit;
    tally = tally_shot(tally, shot);
    const ball_tally_row kept{ball.account_id, ball.hole, ball.placed_at, tally.fairway_hit, tally.green_reached_at, tally.putts,
                              tally.balls_lost, tally.drive_cm, tally.holed_putt_cm};
    if (row) {
        ctx.db[ball_tally_account_id].update(kept);
    } else {
        ctx.db[ball_tally].insert(kept);
    }
    return tally;
}
