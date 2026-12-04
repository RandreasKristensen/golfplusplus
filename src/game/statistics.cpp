#include "game/statistics.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace {
constexpr float centimetres_per_metre = 100.0f;

int centimetres(const float meters) {
    return static_cast<int>(std::lround(std::max(0.0f, meters) * centimetres_per_metre));
}

void raise_to(golfer_statistics& stats, const std::string& id, const std::int64_t value) {
    std::int64_t& kept = stats.totals[id];
    kept = std::max(kept, value);
}

// The score's name by strokes to par, as counted.
const char* score_name(const int to_par) {
    if (to_par <= -3) {
        return stat_albatrosses;
    }
    switch (to_par) {
    case -2:
        return stat_eagles;
    case -1:
        return stat_birdies;
    case 0:
        return stat_pars;
    case 1:
        return stat_bogeys;
    default:
        return stat_double_bogeys;
    }
}
}

hole_tally tally_shot(const hole_tally& tally, const tallied_shot& shot) {
    hole_tally next = tally;
    const bool tee_shot = shot.strokes_before == 0;
    const bool long_hole = shot.par >= 4;
    if (shot.from == ball_lie::green) {
        ++next.putts;
    }
    if (shot.lost) {
        ++next.balls_lost;
        return next;
    }
    if (tee_shot && long_hole) {
        next.fairway_hit = shot.rest == ball_lie::fairway || shot.rest == ball_lie::green || shot.holed;
        next.drive_cm = centimetres(shot.meters);
    }
    if (next.green_reached_at == 0 && (shot.holed || shot.rest == ball_lie::green)) {
        next.green_reached_at = shot.strokes_after;
    }
    if (shot.holed && shot.from == ball_lie::green) {
        next.holed_putt_cm = centimetres(shot.meters);
    }
    return next;
}

bool known_statistic(const std::string& id) {
    static constexpr const char* ids[] = {
        stat_seconds_played, stat_holes_played, stat_rounds_completed, stat_hole_length_m, stat_holes_in_one,
        stat_albatrosses, stat_eagles, stat_birdies, stat_pars, stat_bogeys, stat_double_bogeys,
        stat_fairway_chances, stat_fairways_hit, stat_greens_in_regulation, stat_putts, stat_longest_drive_cm,
        stat_longest_putt_holed_cm, stat_balls_lost, stat_walked_m, stat_driven_m, stat_carts_tipped,
        stat_courses_played};
    return std::any_of(std::begin(ids), std::end(ids), [&id](const char* known) { return id == known; });
}

std::int64_t statistic_value(const golfer_statistics& stats, const std::string& id) {
    if (id == stat_courses_played) {
        return static_cast<std::int64_t>(stats.courses.size());
    }
    const auto found = stats.totals.find(id);
    return found != stats.totals.end() ? found->second : 0;
}

golfer_statistics add_statistic(const golfer_statistics& stats, const std::string& id, const std::int64_t amount) {
    golfer_statistics next = stats;
    if (amount != 0) {
        next.totals[id] += amount;
    }
    return next;
}

golfer_statistics count_hole(const golfer_statistics& stats, const finished_hole& hole) {
    golfer_statistics next = stats;
    const hole_tally& tally = hole.tally;
    ++next.totals[stat_holes_played];
    next.totals[stat_hole_length_m] += std::max(0, hole.length_meters);
    ++next.totals[score_name(hole.strokes - hole.par)];
    if (hole.strokes == 1) {
        ++next.totals[stat_holes_in_one];
    }
    if (hole.par >= 4) {
        ++next.totals[stat_fairway_chances];
        next.totals[stat_fairways_hit] += tally.fairway_hit ? 1 : 0;
        raise_to(next, stat_longest_drive_cm, tally.drive_cm);
    }
    if (tally.green_reached_at > 0 && tally.green_reached_at <= hole.par - 2) {
        ++next.totals[stat_greens_in_regulation];
    }
    next.totals[stat_putts] += tally.putts;
    next.totals[stat_balls_lost] += tally.balls_lost;
    raise_to(next, stat_longest_putt_holed_cm, tally.holed_putt_cm);
    ++next.courses[hole.course_id].holes_played;
    return next;
}

golfer_statistics count_round(const golfer_statistics& stats, const std::string& course_id, const round_state& round,
                              const std::vector<int>& pars) {
    if (!round_finished(round) || round.strokes.size() != pars.size() || round.strokes.empty()) {
        return stats;
    }
    int strokes = 0;
    int par = 0;
    for (std::size_t i = 0; i < pars.size(); ++i) {
        strokes += round.strokes[i].value_or(0);
        par += pars[i];
    }
    golfer_statistics next = stats;
    ++next.totals[stat_rounds_completed];
    course_record& record = next.courses[course_id];
    ++record.rounds_completed;
    if (!record.best_round || strokes < *record.best_round) {
        record.best_round = strokes;
        record.best_round_par = par;
        record.round_holes = static_cast<int>(pars.size());
    }
    return next;
}

std::vector<best_round> best_rounds_by_length(const golfer_statistics& stats) {
    std::map<int, best_round> best;
    for (const auto& [course_id, record] : stats.courses) {
        if (!record.best_round) {
            continue;
        }
        const auto kept = best.find(record.round_holes);
        if (kept == best.end() || *record.best_round < kept->second.strokes) {
            best[record.round_holes] = best_round{course_id, record.round_holes, *record.best_round, record.best_round_par};
        }
    }
    std::vector<best_round> rounds;
    for (const auto& [holes, round] : best) {
        rounds.push_back(round);
    }
    return rounds;
}

std::vector<played_round> score_history_hole(std::vector<played_round> rounds, const std::size_t index,
                                             const std::string& course_id, const std::size_t holes, const std::size_t hole,
                                             const int strokes) {
    if (index >= rounds.size()) {
        rounds.push_back(played_round{course_id, std::vector<int>(holes, 0)});
    }
    played_round& round = index < rounds.size() ? rounds[index] : rounds.back();
    if (hole < round.strokes.size()) {
        round.strokes[hole] = strokes;
    }
    return rounds;
}

counted_meters whole_meters(const float pending, const float meters) {
    const float total = pending + std::max(0.0f, meters);
    const float whole = std::floor(total);
    return counted_meters{static_cast<std::int64_t>(whole), total - whole};
}
