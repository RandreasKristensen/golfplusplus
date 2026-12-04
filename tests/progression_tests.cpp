#include "doctest.h"

#include "game/effects.h"
#include "game/progress_rules.h"
#include "game/progression.h"
#include "game/round_state.h"
#include "game/save_data.h"
#include "game/save_manager.h"
#include "game/skill_catalog.h"

#include "test_support.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>

namespace {
// Three levels: 100 XP reaches level 2, 250 level 3.
skill_catalog test_skills() {
    return *parse_skill_catalog_from_text(R"({"skills": [
                                                {"id": "fitness", "icon": "fitness", "curve": "short"},
                                                {"id": "smoking", "icon": "smoking", "curve": "short", "retired": true}]})",
                                          R"({"curves": {"short": [0, 100, 250]}})");
}
}

TEST_CASE("a level follows its curve and xp counts on past the top") {
    const level_curve curve{{0, 100, 250}};
    CHECK(level_at(curve, 0) == 1);
    CHECK(level_at(curve, 99) == 1);
    CHECK(level_at(curve, 100) == 2);
    CHECK(level_at(curve, 250) == 3);
    CHECK(level_at(curve, 5000000) == 3);
    CHECK(xp_to_next_level(curve, 40) == 60);
    CHECK(xp_to_next_level(curve, 250) == 0);
}

TEST_CASE("adding xp reports what was applied and never throws xp away") {
    skill_progression skills;
    const add_skill_xp_result nothing = add_skill_xp(skills, "golf_swing", 0);
    CHECK(nothing.applied_xp == 0);
    CHECK(skills.empty());

    const add_skill_xp_result new_skill = add_skill_xp(skills, "future_skill", 12);
    CHECK(new_skill.before_xp == 0);
    CHECK(new_skill.after_xp == 12);
    CHECK(new_skill.applied_xp == 12);

    skills["smoking"].xp = 999999;
    CHECK(add_skill_xp(skills, "smoking", 10).applied_xp == 10);
    CHECK(skill_xp(skills, "smoking") == 1000009);
}

TEST_CASE("the skill catalog gives every skill a rising curve") {
    const skill_catalog skills = test_skills();
    REQUIRE(skills.skills.size() == 2U);
    CHECK(skills.skills[1].retired);
    save_data save;
    add_skill_xp(save.skills, "fitness", 120);
    CHECK(skill_level(skills, save.skills, "fitness") == 2);
    CHECK(xp_to_next_level(skills, save.skills, "fitness") == 130);
    CHECK(skill_level(skills, save.skills, "unlisted") == 1);
    const std::map<std::string, int> levels{{"fitness", 2}, {"smoking", 1}};
    CHECK(skill_levels(skills, save.skills) == levels);

    const std::string one_skill = R"({"skills": [{"id": "fitness", "icon": "fitness", "curve": "short"}]})";
    CHECK(parse_skill_catalog_from_text(one_skill, R"({"curves": {"short": [0, 5]}})").has_value());
    CHECK(!parse_skill_catalog_from_text(one_skill, R"({"curves": {"long": [0, 5]}})").has_value());
    CHECK(!parse_skill_catalog_from_text(one_skill, R"({"curves": {"short": [0, 5, 5]}})").has_value());
    CHECK(!parse_skill_catalog_from_text(one_skill, R"({"curves": {"short": [1, 5]}})").has_value());
    CHECK(!parse_skill_catalog_from_text(one_skill, R"({"curves": {"short": [0, 2.5]}})").has_value());
    CHECK(parse_skill_catalog_from_text(one_skill, R"({"curves": {"short": [0, 9223372036854775807]}})").has_value());
    CHECK(!parse_skill_catalog_from_text(one_skill, R"({"curves": {"short": [0, 5, 9223372036854775808]}})").has_value());
    CHECK(!parse_skill_catalog_from_text(
               R"({"skills": [{"id": "fitness", "icon": "a", "curve": "short"}, {"id": "fitness", "icon": "b", "curve": "short"}]})",
               R"({"curves": {"short": [0, 5]}})")
               .has_value());
}

TEST_CASE("xp paid into a skill not listed, or retired, is refused") {
    const skill_catalog skills = test_skills();
    reward_rules rewards;
    rewards.shot = shot_xp_reward{{"fitness"}, 25};
    rewards.dap = xp_reward{"fitness", 10};
    rewards.walking = movement_xp_rate{"fitness", 10.0f};
    rewards.cart_on_road = movement_xp_rate{"fitness", 20.0f};
    CHECK(unpayable_skill(skills, rewards, item_catalog{}).empty());
    rewards.shot.skill_ids = {"fitness", "strenth"};
    CHECK(unpayable_skill(skills, rewards, item_catalog{}) == "strenth");
    rewards.shot.skill_ids = {"fitness"};
    rewards.walking.skill_id = "smoking";
    CHECK(unpayable_skill(skills, rewards, item_catalog{}) == "smoking");
    rewards.walking.skill_id = "fitnes";
    CHECK(unpayable_skill(skills, rewards, item_catalog{}) == "fitnes");
}

TEST_CASE("one shot pays every listed skill the same xp in one update, each through the effects") {
    const shot_xp_reward reward{{"golf_swing", "strength"}, 25};
    const progress_update plain = award_shot_xp(save_data{}, reward, xp_effects{});
    CHECK(skill_xp(plain.progress.skills, "golf_swing") == 25);
    CHECK(skill_xp(plain.progress.skills, "strength") == 25);
    REQUIRE(plain.awarded.size() == 2U);
    CHECK(plain.awarded[0].skill_id == "golf_swing");
    CHECK(plain.awarded[0].xp == 25);
    CHECK(plain.awarded[1].skill_id == "strength");
    CHECK(plain.awarded[1].xp == 25);

    // One award per skill: the server keys each by event and skill, so a skill pays once per event.
    std::set<std::string> paid;
    for (const awarded_xp& award : plain.awarded) {
        paid.insert(award.skill_id);
    }
    CHECK(paid.size() == plain.awarded.size());

    item_effect boost;
    boost.target = std::string(effect_target_xp_prefix) + "strength";
    boost.bucket = effect_bucket::increased;
    boost.value = 1.0f;
    boost.duration = effect_duration::seconds;
    boost.seconds = 30.0f;
    const xp_effects boosted{{active_effect{item_source("charm"), boost, 0, 30000}}, 1000};
    const progress_update with_boost = award_shot_xp(save_data{}, reward, boosted);
    CHECK(skill_xp(with_boost.progress.skills, "golf_swing") == 25);
    CHECK(skill_xp(with_boost.progress.skills, "strength") == 50);

    const progress_update twice = award_shot_xp(plain.progress, reward, xp_effects{});
    CHECK(skill_xp(twice.progress.skills, "golf_swing") == 50);
    CHECK(skill_xp(twice.progress.skills, "strength") == 50);
}

TEST_CASE("the shot reward loader needs a non-empty list of distinct skills and a positive xp") {
    const auto rewards_with = [](const std::string& shot) {
        return R"({"dap_xp":{"skill":"social","xp":10},"shot_xp":)" + shot +
               R"(,"movement_xp":{"walking":{"skill":"fitness","meters_per_xp":10},"cart_on_road":{"skill":"cart_driving","meters_per_xp":20}}})";
    };
    const std::optional<reward_rules> good = parse_rewards_from_text(rewards_with(R"({"skills":["golf_swing","strength"],"xp":25})"));
    REQUIRE(good.has_value());
    const std::vector<std::string> shot_skills{"golf_swing", "strength"};
    CHECK(good->shot.skill_ids == shot_skills);
    CHECK(good->shot.xp == 25);

    CHECK(!parse_rewards_from_text(rewards_with(R"({"xp":25})")).has_value());
    CHECK(!parse_rewards_from_text(rewards_with(R"({"skills":[],"xp":25})")).has_value());
    CHECK(!parse_rewards_from_text(rewards_with(R"({"skills":["golf_swing",""],"xp":25})")).has_value());
    CHECK(!parse_rewards_from_text(rewards_with(R"({"skills":["golf_swing",7],"xp":25})")).has_value());
    CHECK(!parse_rewards_from_text(rewards_with(R"({"skills":"golf_swing","xp":25})")).has_value());
    CHECK(!parse_rewards_from_text(rewards_with(R"({"skills":["strength","strength"],"xp":25})")).has_value());
    CHECK(!parse_rewards_from_text(rewards_with(R"({"skills":["golf_swing"]})")).has_value());
    CHECK(!parse_rewards_from_text(rewards_with(R"({"skills":["golf_swing"],"xp":0})")).has_value());
    CHECK(!parse_rewards_from_text(rewards_with(R"({"skills":["golf_swing"],"xp":-5})")).has_value());
    CHECK(!parse_rewards_from_text(rewards_with(R"({"skill":"golf_swing","xp":25})")).has_value());
}

TEST_CASE("movement xp carries leftover meters") {
    const movement_xp_rate rate{"fitness", 10.0f};
    const movement_xp_update first = award_movement_xp(save_data{}, rate, 0.0f, 25.0f, xp_effects{});
    CHECK(skill_xp(first.update.progress.skills, "fitness") == 2);
    CHECK(near(first.remainder_meters, 5.0f));
    REQUIRE(first.update.awarded.size() == 1U);
    CHECK(first.update.awarded[0].xp == 2);

    const movement_xp_update second = award_movement_xp(first.update.progress, rate, first.remainder_meters, 4.0f, xp_effects{});
    CHECK(skill_xp(second.update.progress.skills, "fitness") == 2);
    CHECK(near(second.remainder_meters, 9.0f));
    CHECK(second.update.awarded.empty());
}

TEST_CASE("a one-off collectible is claimed once and sets its flag") {
    course_world_collectible lost_ball;
    lost_ball.id = "lost_ball";
    lost_ball.world_flag = "found_lost_ball";
    lost_ball.skill_rewards = {{"fitness", 12}};

    save_data save;
    CHECK(collectible_available(save, lost_ball, test_skills()));
    const claim_update claim = claim_collectible(save, lost_ball, test_skills(), xp_effects{});
    CHECK(claim.claimed);
    CHECK(skill_xp(claim.update.progress.skills, "fitness") == 12);
    CHECK(claim.update.progress.collected_ids == std::vector<std::string>{"lost_ball"});
    CHECK(claim.update.progress.world_flags == std::vector<std::string>{"found_lost_ball"});
    CHECK(!collectible_available(claim.update.progress, lost_ball, test_skills()));
    CHECK(!claim_collectible(claim.update.progress, lost_ball, test_skills(), xp_effects{}).claimed);
}

TEST_CASE("a repeatable collectible cools down over completed holes, across rounds") {
    course_world_collectible token;
    token.id = "token";
    token.repeatable = true;
    token.repeatable_cooldown_holes = 2;
    token.skill_rewards = {{"fitness", 5}};

    save_data save;
    save.holes_completed = 7;
    save = claim_collectible(save, token, test_skills(), xp_effects{}).update.progress;
    CHECK(save.repeatable_collectibles["token"].claim_count == 1);
    CHECK(!collectible_available(save, token, test_skills()));

    save = apply_hole_completed(save);
    CHECK(!collectible_available(save, token, test_skills()));
    save = apply_hole_completed(save);
    CHECK(collectible_available(save, token, test_skills()));
}

TEST_CASE("collectible requirements check skill level, flags and courses") {
    course_world_collectible cache;
    cache.id = "cache";
    cache.requirement.skill_id = "fitness";
    cache.requirement.min_level = 2;
    cache.requirement.required_world_flag = "found_map";
    cache.requirement.required_completed_course_id = "course_01";

    save_data save;
    add_skill_xp(save.skills, "fitness", 100);
    save.world_flags = {"found_map"};
    CHECK(!collectible_available(save, cache, test_skills()));
    save = apply_course_completed(save, "course_01");
    CHECK(collectible_available(save, cache, test_skills()));
    CHECK(apply_course_completed(save, "course_01").completed_course_ids.size() == 1U);
}

TEST_CASE("save data round trips") {
    save_data save;
    save.completed_course_ids = {"course_01"};
    save.holes_completed = 11;
    save.skills["golf_swing"].xp = 125;
    save.skills["fitness"].xp = 3000000000;
    save.skills["future_skill"].xp = 42;
    save.collected_ids = {"lost_ball"};
    save.repeatable_collectibles["token"] = repeatable_collectible_state{2, 9};
    save.repeatable_collectibles["never"] = repeatable_collectible_state{0, std::nullopt};
    save.world_flags = {"found_cache"};

    const std::optional<save_data> parsed = parse_save_data(save_data_to_json(save));
    REQUIRE(parsed.has_value());
    CHECK(parsed->version == current_save_version);
    CHECK(parsed->completed_course_ids == save.completed_course_ids);
    CHECK(parsed->holes_completed == 11);
    CHECK(skill_xp(parsed->skills, "golf_swing") == 125);
    CHECK(skill_xp(parsed->skills, "fitness") == 3000000000);
    CHECK(skill_xp(parsed->skills, "future_skill") == 42);
    CHECK(parsed->collected_ids == save.collected_ids);
    CHECK(parsed->repeatable_collectibles.at("token").claim_count == 2);
    CHECK(parsed->repeatable_collectibles.at("token").claimed_at_holes_completed == std::optional<int>(9));
    CHECK(!parsed->repeatable_collectibles.at("never").claimed_at_holes_completed);
    CHECK(parsed->world_flags == save.world_flags);
}

TEST_CASE("old saves migrate and newer saves are refused") {
    const std::optional<save_data> v5 = parse_save_data(R"({
      "version": 5, "money": 5, "current_hole_index": 3, "hole_scores": {"0": 4},
      "skills": {"smoking": 12, "future_skill": 17},
      "repeatable_collectibles": {"token": {"claim_count": 2, "last_claimed_hole_index": 5}}
    })");
    REQUIRE(v5.has_value());
    CHECK(v5->version == current_save_version);
    CHECK(v5->holes_completed == 0);
    CHECK(skill_xp(v5->skills, "smoking") == 12);
    CHECK(skill_xp(v5->skills, "future_skill") == 17);
    CHECK(v5->repeatable_collectibles.at("token").claim_count == 2);
    CHECK(!v5->repeatable_collectibles.at("token").claimed_at_holes_completed);

    CHECK(parse_save_data("{}").has_value());
    CHECK(!parse_save_data(R"({"version": 99})").has_value());
    CHECK(!parse_save_data("not json").has_value());
}

TEST_CASE("the save file is written and read back") {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "golfpp_test_save";
    std::filesystem::remove_all(root);
    const std::filesystem::path path = save_file_path(root);

    const save_load_result fresh = load_save(path);
    CHECK(!fresh.loaded_existing);
    CHECK(!fresh.existing_was_unreadable);

    save_data save;
    save.skills["golf_swing"].xp = 15;
    REQUIRE(write_save(path, save));
    save.skills["golf_swing"].xp = 20;
    REQUIRE(write_save(path, save));

    const save_load_result loaded = load_save(path);
    CHECK(loaded.loaded_existing);
    CHECK(skill_xp(loaded.save.skills, "golf_swing") == 20);
    CHECK(!std::filesystem::exists(path.string() + ".tmp"));
    CHECK(!std::filesystem::exists(path.string() + ".bak"));

    std::filesystem::remove_all(root);
}

TEST_CASE("an unreadable save is backed up, never silently lost") {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "golfpp_test_bad_save";
    std::filesystem::remove_all(root);
    const std::filesystem::path path = save_file_path(root);
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << "{ corrupt";

    const save_load_result result = load_save(path);
    CHECK(!result.loaded_existing);
    CHECK(result.existing_was_unreadable);
    REQUIRE(!result.unreadable_backup.empty());
    CHECK(std::filesystem::exists(result.unreadable_backup));

    std::filesystem::remove_all(root);
}

TEST_CASE("a round finishes once every hole has a score") {
    round_state round = start_round(3);
    CHECK(!round_finished(round));

    round = complete_hole(round, 1, 4);
    CHECK(hole_played(round, 1));
    CHECK(round.current_hole_index == 2U);
    CHECK(!round_finished(round));

    round = complete_hole(round, 2, 5);
    CHECK(round.current_hole_index == 0U);
    round = complete_hole(round, 0, 3);
    CHECK(round_finished(round));
    CHECK(!round_finished(start_round(0)));
}
