#pragma once

// A golfer's statistics (docs/todo/statistics.md): counted from the events
// that already score a hole, finish a round or pay movement XP, never from a
// claim. Pure: offline play applies these to the save, the server to its rows.
// Statistic ids are forever, as skill ids are.

#include "game/game_tuning.h"
#include "game/round_state.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

inline constexpr const char* stat_seconds_played = "seconds_played";  // online only
inline constexpr const char* stat_holes_played = "holes_played";
inline constexpr const char* stat_rounds_completed = "rounds_completed";
inline constexpr const char* stat_hole_length_m = "hole_length_m";  // the holes' lengths, tee to green
inline constexpr const char* stat_holes_in_one = "holes_in_one";
inline constexpr const char* stat_albatrosses = "albatrosses";  // three under or better
inline constexpr const char* stat_eagles = "eagles";
inline constexpr const char* stat_birdies = "birdies";
inline constexpr const char* stat_pars = "pars";
inline constexpr const char* stat_bogeys = "bogeys";
inline constexpr const char* stat_double_bogeys = "double_bogeys";  // two over or worse
inline constexpr const char* stat_fairway_chances = "fairway_chances";  // par 4 and 5 holes
inline constexpr const char* stat_fairways_hit = "fairways_hit";
inline constexpr const char* stat_greens_in_regulation = "greens_in_regulation";
inline constexpr const char* stat_putts = "putts";
inline constexpr const char* stat_longest_drive_cm = "longest_drive_cm";
inline constexpr const char* stat_longest_putt_holed_cm = "longest_putt_holed_cm";
inline constexpr const char* stat_balls_lost = "balls_lost";
inline constexpr const char* stat_walked_m = "walked_m";
inline constexpr const char* stat_driven_m = "driven_m";
inline constexpr const char* stat_carts_tipped = "carts_tipped";
// Not stored: how many courses have a record.
inline constexpr const char* stat_courses_played = "courses_played";

// A course played: stamped by its first scored hole.
struct course_record {
    int holes_played = 0;
    int rounds_completed = 0;
    // The best full card's gross strokes, its par and its length in holes.
    std::optional<int> best_round;
    int best_round_par = 0;
    int round_holes = 0;
};
inline bool operator==(const course_record& a, const course_record& b) {
    return a.holes_played == b.holes_played && a.rounds_completed == b.rounds_completed && a.best_round == b.best_round &&
        a.best_round_par == b.best_round_par && a.round_holes == b.round_holes;
}
inline bool operator!=(const course_record& a, const course_record& b) {
    return !(a == b);
}

struct golfer_statistics {
    std::map<std::string, std::int64_t> totals;    // missing is 0
    std::map<std::string, course_record> courses;  // by course id
};

// What a hole's shots have done so far, carried with the ball in play and
// counted when it is holed. A new ball starts empty.
struct hole_tally {
    bool fairway_hit = false;
    int green_reached_at = 0;  // the strokes when first on the green or holed; 0 not yet
    int putts = 0;
    int balls_lost = 0;
    int drive_cm = 0;  // the tee shot on a par 4 or 5
    int holed_putt_cm = 0;
};

struct tallied_shot {
    int par = 0;
    int strokes_before = 0;  // strokes on the hole before this one
    int strokes_after = 0;   // with this one and its penalties
    ball_lie from = ball_lie::tee;
    ball_lie rest = ball_lie::tee;
    bool holed = false;
    bool lost = false;
    float meters = 0.0f;  // horizontal, from where it was hit to where it rests
};

hole_tally tally_shot(const hole_tally& tally, const tallied_shot& shot);

struct finished_hole {
    std::string course_id;
    int par = 0;
    int strokes = 0;
    int length_meters = 0;
    hole_tally tally;
};

// Whether `id` names a statistic (stored or not).
bool known_statistic(const std::string& id);
std::int64_t statistic_value(const golfer_statistics& stats, const std::string& id);
golfer_statistics add_statistic(const golfer_statistics& stats, const std::string& id, std::int64_t amount);
golfer_statistics count_hole(const golfer_statistics& stats, const finished_hole& hole);
// A finished card on `course_id` (every hole scored), `pars` hole by hole.
golfer_statistics count_round(const golfer_statistics& stats, const std::string& course_id, const round_state& round,
                              const std::vector<int>& pars);

// The best round of each length played (6, 9, 18 holes...), shortest first.
struct best_round {
    std::string course_id;
    int holes = 0;
    int strokes = 0;
    int par = 0;
};
std::vector<best_round> best_rounds_by_length(const golfer_statistics& stats);

// A round as the book's history keeps it: its course and each hole's
// strokes, 0 for a hole not played (a round left early keeps what it has).
struct played_round {
    std::string course_id;
    std::vector<int> strokes;
};
inline bool operator==(const played_round& a, const played_round& b) {
    return a.course_id == b.course_id && a.strokes == b.strokes;
}

// `rounds` with hole `hole` of round `index` scored `strokes`; past the end,
// a new round of `holes` holes on `course_id` is begun for it.
std::vector<played_round> score_history_hole(std::vector<played_round> rounds, std::size_t index, const std::string& course_id,
                                             std::size_t holes, std::size_t hole, int strokes);

// `meters` more moved on top of `pending`: the whole metres to count, and the
// rest, kept for the next.
struct counted_meters {
    std::int64_t whole = 0;
    float pending = 0.0f;
};
counted_meters whole_meters(float pending, float meters);
