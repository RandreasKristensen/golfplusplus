#include "doctest.h"

#include "game/achievements.h"
#include "game/progress_rules.h"
#include "game/save_data.h"
#include "game/statistics.h"

#include "test_support.h"

#include <string>
#include <vector>

namespace {
finished_hole hole_of(const int par, const int strokes, const hole_tally& tally = {}) {
    return finished_hole{"links", par, strokes, 350, tally};
}

round_state card(const std::vector<int>& strokes) {
    round_state round = start_round(strokes.size());
    for (std::size_t i = 0; i < strokes.size(); ++i) {
        round = complete_hole(round, i, strokes[i]);
    }
    return round;
}

achievement_catalog test_achievements() {
    return *parse_achievement_catalog_from_text(R"({"release_stage": "alpha", "achievements": [
        {"id": "first_birdie", "kind": "statistic", "statistic": "birdies", "at_least": 1},
        {"id": "birdman", "kind": "statistic", "statistic": "birdies", "at_least": 2, "title": "before"},
        {"id": "break_10", "kind": "round_strokes", "round_holes": 3, "at_most": 10},
        {"id": "under_par", "kind": "course_under_par", "title": "after"},
        {"id": "alpha_tester", "kind": "release_stage", "stage": "alpha", "title": "before"},
        {"id": "beta_tester", "kind": "release_stage", "stage": "beta"}]})");
}
}

TEST_CASE("a hole's score is counted by its name, and a hole in one besides") {
    golfer_statistics stats;
    stats = count_hole(stats, hole_of(4, 3));
    stats = count_hole(stats, hole_of(5, 3));
    stats = count_hole(stats, hole_of(5, 2));
    stats = count_hole(stats, hole_of(3, 1));
    stats = count_hole(stats, hole_of(4, 4));
    stats = count_hole(stats, hole_of(4, 5));
    stats = count_hole(stats, hole_of(4, 9));
    CHECK(statistic_value(stats, stat_holes_played) == 7);
    CHECK(statistic_value(stats, stat_birdies) == 1);
    CHECK(statistic_value(stats, stat_eagles) == 2);  // 3 on a 5, and the ace on a 3
    CHECK(statistic_value(stats, stat_albatrosses) == 1);
    CHECK(statistic_value(stats, stat_holes_in_one) == 1);
    CHECK(statistic_value(stats, stat_pars) == 1);
    CHECK(statistic_value(stats, stat_bogeys) == 1);
    CHECK(statistic_value(stats, stat_double_bogeys) == 1);
    CHECK(statistic_value(stats, stat_hole_length_m) == 7 * 350);
    CHECK(statistic_value(stats, stat_courses_played) == 1);
    CHECK(stats.courses.at("links").holes_played == 7);
}

TEST_CASE("a hole's shots tally fairways, greens in regulation, putts, the drive and the putt holed") {
    hole_tally tally;
    // A par 4: drive 250 m to the fairway, approach onto the green, two putts, the last from 3 m.
    tally = tally_shot(tally, tallied_shot{4, 0, 1, ball_lie::tee, ball_lie::fairway, false, false, 250.0f});
    tally = tally_shot(tally, tallied_shot{4, 1, 2, ball_lie::fairway, ball_lie::green, false, false, 120.0f});
    tally = tally_shot(tally, tallied_shot{4, 2, 3, ball_lie::green, ball_lie::green, false, false, 8.0f});
    tally = tally_shot(tally, tallied_shot{4, 3, 4, ball_lie::green, ball_lie::green, true, false, 3.0f});
    CHECK(tally.fairway_hit);
    CHECK(tally.green_reached_at == 2);
    CHECK(tally.putts == 2);
    CHECK(tally.drive_cm == 25000);
    CHECK(tally.holed_putt_cm == 300);
    golfer_statistics stats = count_hole({}, hole_of(4, 4, tally));
    CHECK(statistic_value(stats, stat_fairway_chances) == 1);
    CHECK(statistic_value(stats, stat_fairways_hit) == 1);
    CHECK(statistic_value(stats, stat_greens_in_regulation) == 1);
    CHECK(statistic_value(stats, stat_putts) == 2);
    CHECK(statistic_value(stats, stat_longest_drive_cm) == 25000);
    CHECK(statistic_value(stats, stat_longest_putt_holed_cm) == 300);

    // A par 4 in the rough, a ball lost in water, on the green in four: no
    // fairway, no green in regulation; the longest drive stays the longer.
    hole_tally missed;
    missed = tally_shot(missed, tallied_shot{4, 0, 1, ball_lie::tee, ball_lie::rough, false, false, 200.0f});
    missed = tally_shot(missed, tallied_shot{4, 1, 3, ball_lie::rough, ball_lie::rough, false, true, 0.0f});
    missed = tally_shot(missed, tallied_shot{4, 3, 4, ball_lie::rough, ball_lie::green, false, false, 90.0f});
    missed = tally_shot(missed, tallied_shot{4, 4, 5, ball_lie::green, ball_lie::green, true, false, 1.0f});
    CHECK(!missed.fairway_hit);
    CHECK(missed.balls_lost == 1);
    stats = count_hole(stats, hole_of(4, 5, missed));
    CHECK(statistic_value(stats, stat_fairway_chances) == 2);
    CHECK(statistic_value(stats, stat_fairways_hit) == 1);
    CHECK(statistic_value(stats, stat_greens_in_regulation) == 1);
    CHECK(statistic_value(stats, stat_balls_lost) == 1);
    CHECK(statistic_value(stats, stat_longest_drive_cm) == 25000);

    // A par 3 has no fairway to hit, and its tee shot is no drive.
    hole_tally short_hole;
    short_hole = tally_shot(short_hole, tallied_shot{3, 0, 1, ball_lie::tee, ball_lie::green, false, false, 300.0f});
    stats = count_hole(stats, hole_of(3, 3, short_hole));
    CHECK(statistic_value(stats, stat_fairway_chances) == 2);
    CHECK(statistic_value(stats, stat_greens_in_regulation) == 2);
    CHECK(statistic_value(stats, stat_longest_drive_cm) == 25000);
}

TEST_CASE("a full card keeps the best gross round per course and per round length") {
    golfer_statistics stats;
    stats = count_round(stats, "short", card({3, 4, 3}), {3, 3, 3});
    stats = count_round(stats, "short", card({4, 4, 4}), {3, 3, 3});
    stats = count_round(stats, "other_short", card({2, 3, 3}), {3, 3, 3});
    stats = count_round(stats, "long", card({5, 5, 5, 5}), {4, 4, 4, 4});
    CHECK(statistic_value(stats, stat_rounds_completed) == 4);
    CHECK(stats.courses.at("short").rounds_completed == 2);
    CHECK(stats.courses.at("short").best_round == 10);
    CHECK(stats.courses.at("short").best_round_par == 9);
    const std::vector<best_round> best = best_rounds_by_length(stats);
    REQUIRE(best.size() == 2U);
    CHECK(best[0].holes == 3);
    CHECK(best[0].course_id == "other_short");
    CHECK(best[0].strokes == 8);
    CHECK(best[1].holes == 4);
    CHECK(best[1].strokes == 20);

    round_state unfinished = start_round(3);
    unfinished = complete_hole(unfinished, 0, 3);
    CHECK(count_round(stats, "short", unfinished, {3, 3, 3}).totals == stats.totals);
}

TEST_CASE("distance is counted in whole metres, the rest kept for the next") {
    counted_meters counted = whole_meters(0.0f, 0.6f);
    CHECK(counted.whole == 0);
    counted = whole_meters(counted.pending, 0.6f);
    CHECK(counted.whole == 1);
    CHECK(near(counted.pending, 0.2f, 0.0001f));
    CHECK(whole_meters(0.0f, -5.0f).whole == 0);
}

TEST_CASE("achievements are earned from the statistics, per course where they say") {
    const achievement_catalog catalog = test_achievements();
    save_data save;
    save = apply_hole_statistics(save, hole_of(4, 3), catalog);
    CHECK((save.achievements == std::vector<std::string>{"first_birdie"}));
    save = apply_hole_statistics(save, hole_of(4, 3), catalog);
    CHECK((save.achievements == std::vector<std::string>{"first_birdie", "birdman"}));
    save = apply_round_statistics(save, "links", card({3, 3, 3}), {4, 4, 4}, catalog);
    CHECK((save.achievements == std::vector<std::string>{"first_birdie", "birdman", "break_10", "under_par:links"}));
    // Level par on another course earns nothing more.
    save = apply_round_statistics(save, "moor", card({4, 4, 4}), {4, 4, 4}, catalog);
    CHECK(save.achievements.size() == 4U);
    CHECK(earn_stage_achievements(save.achievements, catalog).back() == "alpha_tester");

    const std::optional<earned_achievement> course = find_earned(catalog, "under_par:links");
    REQUIRE(course.has_value());
    CHECK(course->definition->id == "under_par");
    CHECK(course->course_id == "links");
    CHECK(!find_earned(catalog, "under_par").has_value());
    CHECK(!find_earned(catalog, "birdman:links").has_value());
    CHECK((earned_titles(catalog, earn_stage_achievements(save.achievements, catalog)) ==
           std::vector<std::string>{"birdman", "under_par:links", "alpha_tester"}));
}

TEST_CASE("an achievement file is refused for an unknown statistic, kind or title, or a repeated id") {
    CHECK(!parse_achievement_catalog_from_text(
        R"({"release_stage": "alpha", "achievements": [{"id": "x", "kind": "statistic", "statistic": "nope", "at_least": 1}]})"));
    CHECK(!parse_achievement_catalog_from_text(R"({"release_stage": "alpha", "achievements": [{"id": "x", "kind": "nope"}]})"));
    CHECK(!parse_achievement_catalog_from_text(
        R"({"release_stage": "alpha", "achievements": [{"id": "x", "kind": "course_under_par", "title": "middle"}]})"));
    CHECK(!parse_achievement_catalog_from_text(R"({"release_stage": "alpha", "achievements": [
        {"id": "x", "kind": "course_under_par"}, {"id": "x", "kind": "course_under_par"}]})"));
    CHECK(!parse_achievement_catalog_from_text(R"({"achievements": []})"));
}

TEST_CASE("the shipped achievements load, each named, each title worded") {
    const game_content& content = shipped_content();
    const text_assets& text = shipped_text_assets();
    REQUIRE(!content.achievements.achievements.empty());
    for (const achievement_definition& definition : content.achievements.achievements) {
        const std::string name = "achievement." + definition.id;
        const std::string about = name + ".about";
        CHECK(text.strings.entries.count(name) == 1U);
        CHECK(text.strings.entries.count(about) == 1U);
        if (definition.title != title_place::none) {
            const std::string title = "title." + definition.id;
            CHECK(text.strings.entries.count(title) == 1U);
        }
    }
}

TEST_CASE("statistics, achievements and the title survive the save") {
    save_data save;
    save.statistics = count_hole({}, hole_of(4, 3));
    save.statistics = count_round(save.statistics, "links", card({3, 4}), {4, 4});
    save.achievements = {"first_birdie", "under_par:links"};
    save.title = "under_par:links";
    const std::optional<save_data> read = parse_save_data(save_data_to_json(save));
    REQUIRE(read.has_value());
    CHECK(read->statistics.totals == save.statistics.totals);
    CHECK(read->statistics.courses.at("links").best_round == 7);
    CHECK(read->statistics.courses.at("links").best_round_par == 8);
    CHECK(read->statistics.courses.at("links").round_holes == 2);
    CHECK(read->statistics.courses.at("links").holes_played == 1);
    CHECK(read->achievements == save.achievements);
    CHECK(read->title == save.title);
}
