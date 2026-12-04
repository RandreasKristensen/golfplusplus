#pragma once

// The statistics' and achievements' tables (game/statistics.h,
// game/achievements.h). Included by lib.cpp only, after its own tables.

// A golfer's statistic (game/statistics.h), once it is counted.
struct golfer_statistic_row {
    std::uint64_t id;
    std::uint64_t golfer_id;
    std::string statistic_id;
    std::int64_t value;
};
SPACETIMEDB_STRUCT(golfer_statistic_row, id, golfer_id, statistic_id, value)
SPACETIMEDB_TABLE(golfer_statistic_row, golfer_statistic, Private)
FIELD_PrimaryKeyAutoInc(golfer_statistic, id)
FIELD_Index(golfer_statistic, golfer_id)

// A course a golfer has played (game/statistics.h course_record): its stamp
// and best full card, best_round 0 when none.
struct golfer_course_row {
    std::uint64_t id;
    std::uint64_t golfer_id;
    std::string course_id;
    std::int32_t holes_played;
    std::int32_t rounds_completed;
    std::int32_t best_round;
    std::int32_t best_round_par;
    std::int32_t round_holes;
};
SPACETIMEDB_STRUCT(golfer_course_row, id, golfer_id, course_id, holes_played, rounds_completed, best_round, best_round_par,
                   round_holes)
SPACETIMEDB_TABLE(golfer_course_row, golfer_course, Private)
FIELD_PrimaryKeyAutoInc(golfer_course, id)
FIELD_Index(golfer_course, golfer_id)

// An achievement an account earned (game/achievements.h). The account's, not
// a golfer's: never in each_golfer_table, so it is kept through release
// while the alpha's progress goes. Only ever added to.
struct achievement_row {
    std::uint64_t id;
    std::uint64_t account_id;
    std::string achievement_id;
    Timestamp earned_at;
};
SPACETIMEDB_STRUCT(achievement_row, id, account_id, achievement_id, earned_at)
SPACETIMEDB_TABLE(achievement_row, achievement, Private)
FIELD_PrimaryKeyAutoInc(achievement, id)
FIELD_Index(achievement, account_id)

// A round in a golfer's history (game/statistics.h played_round): each
// hole's strokes, one byte each, 0 not played. Written hole by hole as the
// round is played; the book reads it a page at a time (my_round_history).
struct round_history_row {
    std::uint64_t id;
    std::uint64_t golfer_id;
    std::string course_id;
    std::vector<std::uint8_t> strokes;
};
SPACETIMEDB_STRUCT(round_history_row, id, golfer_id, course_id, strokes)
SPACETIMEDB_TABLE(round_history_row, round_history, Private)
FIELD_PrimaryKeyAutoInc(round_history, id)
FIELD_Index(round_history, golfer_id)

// The page of my history my book asks for: the rounds before `before_id`
// (0: from the newest), `request_id` the client's number for the request.
struct history_page_row {
    std::uint64_t account_id;
    std::uint64_t before_id;
    std::uint64_t request_id;
};
SPACETIMEDB_STRUCT(history_page_row, account_id, before_id, request_id)
SPACETIMEDB_TABLE(history_page_row, history_page, Private)
FIELD_PrimaryKey(history_page, account_id)

// The shots so far on the scored ball in play (game/statistics.h hole_tally),
// for the ball `hole` and `placed_at` name: another ball starts afresh.
struct ball_tally_row {
    std::uint64_t account_id;
    std::int32_t hole;
    std::int64_t placed_at;
    bool fairway_hit;
    std::int32_t green_reached_at;
    std::int32_t putts;
    std::int32_t balls_lost;
    std::int32_t drive_cm;
    std::int32_t holed_putt_cm;
};
SPACETIMEDB_STRUCT(ball_tally_row, account_id, hole, placed_at, fairway_hit, green_reached_at, putts, balls_lost, drive_cm,
                   holed_putt_cm)
SPACETIMEDB_TABLE(ball_tally_row, ball_tally, Private)
FIELD_PrimaryKey(ball_tally, account_id)
