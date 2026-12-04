#pragma once

// A golfer whose book is as full as it gets: every statistic at its widest,
// every course played, every achievement earned, a long history of rounds
// on the course with the longest name. For the book's fit and paging tests.

#include "game/game_state.h"
#include "game/statistics.h"

#include "test_support.h"

#include <algorithm>
#include <string>

inline game_state busy_book_game(const int rounds = 30) {
    const game_content& content = shipped_content();
    game_state game = make_game_state(content, save_data{});
    golfer_statistics& stats = game.save.statistics;
    for (const char* id : {stat_seconds_played, stat_holes_played, stat_rounds_completed, stat_hole_length_m, stat_holes_in_one,
                           stat_albatrosses, stat_eagles, stat_birdies, stat_pars, stat_bogeys, stat_double_bogeys,
                           stat_fairway_chances, stat_fairways_hit, stat_greens_in_regulation, stat_putts,
                           stat_longest_drive_cm, stat_longest_putt_holed_cm, stat_balls_lost, stat_walked_m, stat_driven_m,
                           stat_carts_tipped}) {
        stats.totals[id] = 9999999;
    }
    std::string longest = content.courses.front().id;
    for (const course_definition& course : content.courses) {
        stats.courses[course.id] = course_record{9999, 9999, 199, 72, 18};  // a round of 199 is about the most anyone plays
        if (course.name.size() > game.course_names.at(longest).size()) {
            longest = course.id;
        }
    }
    for (const achievement_definition& definition : content.achievements.achievements) {
        if (definition.kind != achievement_kind::course_under_par) {
            game.save.achievements.push_back(definition.id);
            continue;
        }
        for (const course_definition& course : content.courses) {
            game.save.achievements.push_back(definition.id + ":" + course.id);
        }
    }
    for (int i = 0; i < rounds; ++i) {
        game.save.rounds.push_back(played_round{longest, std::vector<int>(18, 12)});
    }
    return game;
}
