#include "doctest.h"

#include "game/course_session.h"
#include "game/game_state.h"
#include "game/interactables.h"
#include "game/mode_dispatch.h"
#include "game/motion_sync.h"
#include "game/net_types.h"
#include "game/progress_rules.h"
#include "game/progression.h"
#include "game/round_state.h"
#include "game/save_data.h"
#include "physics/vector_math.h"

#include "test_support.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

namespace {
// A state that has already earned some offline progress, so a stray write to
// it would show.
game_state in_mode(game_state state, const play_mode play) {
    state.play = play;
    if (play == play_mode::online) {
        state.online.account_id = 1;
        state.online.carts[1] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};
    }
    add_skill_xp(state.save.skills, "fitness", 7);
    return state;
}

std::string json_of(const save_data& save) {
    return save_data_to_json(save);
}

std::vector<net_command_type> command_types(const game_state& state) {
    std::vector<net_command_type> types;
    for (const net_command& command : state.net_commands) {
        types.push_back(command.type);
    }
    return types;
}

// Commands other than motion, which online play sends whenever it moves.
std::vector<net_command> gameplay_commands(const game_state& state) {
    std::vector<net_command> commands;
    for (const net_command& command : state.net_commands) {
        if (command.type != net_command_type::motion) {
            commands.push_back(command);
        }
    }
    return commands;
}

struct mode_pair {
    game_state offline;
    game_state online;
};

// Runs `act` on the same start in both modes, then checks the separation
// rules: offline never pushes commands or touches online progress, and online
// never changes the offline save or asks for it to be written.
mode_pair run_both(const game_state& start, const std::function<void(game_state&)>& act) {
    mode_pair pair{in_mode(start, play_mode::offline), in_mode(start, play_mode::online)};
    const std::string offline_save = json_of(pair.offline.save);
    const std::string online_progress = json_of(pair.offline.online.progress);
    act(pair.offline);
    act(pair.online);

    CHECK(pair.offline.net_commands.empty());
    CHECK(json_of(pair.offline.online.progress) == online_progress);
    CHECK(json_of(pair.online.save) == offline_save);
    CHECK(!pair.online.save_requested);
    CHECK(json_of(pair.online.online.progress) == online_progress);
    return pair;
}

game_input walk_forward() {
    game_input input;
    input.forward_held = true;
    return input;
}

net_tuning test_net_tuning() {
    net_tuning tuning;
    tuning.motion_heartbeat_seconds = 2.0f;
    tuning.motion_min_interval_seconds = 0.25f;
    tuning.motion_correction_distance = 1.0f;
    tuning.motion_correction_yaw = 0.35f;
    return tuning;
}
}

TEST_CASE("a shot gives swing xp offline and sends take_shot online") {
    const mode_pair pair = run_both(started_hole(), [](game_state& state) { hit_selected_club(state); });

    for (const std::string& skill_id : pair.offline.rewards.shot.skill_ids) {
        CHECK(skill_xp(pair.offline.save.skills, skill_id) >= pair.offline.rewards.shot.xp);
    }
    const std::vector<net_command> sent = gameplay_commands(pair.online);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].type == net_command_type::take_shot);
    CHECK(sent[0].stroke == 1);
    CHECK(sent[0].shot.club_id == pair.online.clubs[pair.online.selected_club].id);
    CHECK(pair.online.shot.has_value());
    CHECK(pair.online.ball->strokes == 1);
}

TEST_CASE("the offline shot xp is what the server stores: one award per skill, equal to the save's gain") {
    game_state state = started_hole();
    const save_data before = state.save;
    // The server pays exactly this update's awards, one xp_award per skill.
    const progress_update paid = award_shot_xp(before, state.rewards.shot, current_xp_effects(state));
    record_shot(state, shot_setup{});

    REQUIRE(paid.awarded.size() == state.rewards.shot.skill_ids.size());
    for (std::size_t i = 0; i < paid.awarded.size(); ++i) {
        const std::string& skill_id = state.rewards.shot.skill_ids[i];
        CHECK(paid.awarded[i].skill_id == skill_id);
        CHECK(paid.awarded[i].xp == state.rewards.shot.xp);
        CHECK(skill_xp(state.save.skills, skill_id) - skill_xp(before.skills, skill_id) == paid.awarded[i].xp);
    }
    CHECK(json_of(state.save) == json_of(paid.progress));
}

TEST_CASE("using items gives their xp offline and asks the server online; drinking earns none") {
    game_input both;
    both.use_smokable = true;
    both.use_drinkable = true;
    const mode_pair pair = run_both(started_hole(), [&both](game_state& state) { update_game(state, both, 0.016f); });

    const item_definition& cigarette = *pair.offline.items.find(pair.offline.default_loadout.smokable);
    const xp_reward& smoke_xp = *cigarette.use->xp_per_use;
    CHECK(skill_xp(pair.offline.save.skills, smoke_xp.skill_id) >= smoke_xp.xp);
    CHECK(skill_xp(pair.online.online.progress.skills, smoke_xp.skill_id) == 0);
    const std::vector<net_command> sent = gameplay_commands(pair.online);
    REQUIRE(sent.size() == 2U);
    CHECK(sent[0].type == net_command_type::use_item);
    CHECK(sent[0].item_id == pair.online.default_loadout.smokable);
    CHECK(sent[1].item_id == pair.online.default_loadout.drinkable);
    CHECK(pair.online.smoking.has_value());
    CHECK(pair.online.drinking.has_value());
}

TEST_CASE("walking earns movement xp offline only") {
    const mode_pair pair = run_both(started_hole(), [](game_state& state) {
        for (int i = 0; i < 40; ++i) {
            update_game(state, walk_forward(), 0.05f);
        }
    });

    CHECK(skill_xp(pair.offline.save.skills, pair.offline.rewards.walking.skill_id) > 7);
    CHECK(gameplay_commands(pair.online).empty());
    CHECK(!pair.online.net_commands.empty());
}

TEST_CASE("driving on a road earns cart xp offline only") {
    game_state start = started_game(fixture_hub_course());
    const std::vector<glm::vec3>& road = start.world.cart_roads.front().polyline;
    start.player.position = road.front();
    start.player.yaw = yaw_towards(road[0], road[1]);
    sit_in_cart(start);
    game_input drive;
    drive.forward_held = true;

    const mode_pair pair = run_both(start, [&drive](game_state& state) {
        for (int i = 0; i < 160; ++i) {
            update_game(state, drive, 0.05f);
        }
    });

    CHECK(skill_xp(pair.offline.save.skills, pair.offline.rewards.cart_on_road.skill_id) > 0);
    CHECK(gameplay_commands(pair.online).empty());
}

TEST_CASE("a collectible is claimed on the save offline and sent online") {
    game_state start = started_game(fixture_hub_course());
    const course_world_collectible lost_ball = start.world.collectibles[1];
    start.player.position = lost_ball.position;

    const mode_pair pair = run_both(start, [](game_state& state) { update_game(state, interact_input(), 0.016f); });

    CHECK(pair.offline.save.collected_ids == std::vector<std::string>{lost_ball.id});
    const std::vector<net_command> sent = gameplay_commands(pair.online);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].type == net_command_type::claim_collectible);
    CHECK(sent[0].collectible_id == lost_ball.id);
}

TEST_CASE("an online claim is not sent again until the server answers") {
    game_state state = in_mode(started_game(fixture_hub_course()), play_mode::online);
    const course_world_collectible lost_ball = state.world.collectibles[1];
    state.player.position = lost_ball.position;

    update_game(state, interact_input(), 0.016f);
    update_game(state, interact_input(), 0.016f);
    CHECK(gameplay_commands(state).size() == 1U);
    CHECK(state.online.pending_claims == std::vector<std::string>{lost_ball.id});

    // Other progress (movement XP, say) is not the claim's answer.
    receive_online_progress(state, state.online.progress);
    CHECK(state.online.pending_claims == std::vector<std::string>{lost_ball.id});
    update_game(state, interact_input(), 0.016f);
    CHECK(gameplay_commands(state).size() == 1U);

    // Its answer is the collectible showing up claimed.
    save_data answered = state.online.progress;
    answered.collected_ids.push_back(lost_ball.id);
    receive_online_progress(state, answered);
    CHECK(state.online.pending_claims.empty());
}

TEST_CASE("teeing up sends tee_up online") {
    game_state start = started_game(fixture_hub_course());
    start.player.position = start.world.hole_starts[1].position;

    const mode_pair pair = run_both(start, [](game_state& state) { update_game(state, interact_input(), 0.016f); });

    CHECK(ball_in_play(pair.offline));
    const std::vector<net_command> sent = gameplay_commands(pair.online);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].type == net_command_type::tee_up);
    CHECK(sent[0].hole_index == 1U);
    CHECK(!sent[0].give_up);
    CHECK(ball_in_play(pair.online));
}

TEST_CASE("giving up a hole sends give_up_hole online") {
    const mode_pair pair = run_both(started_hole(), [](game_state& state) { give_up_hole(state); });
    CHECK(!pair.offline.ball.has_value());
    const std::vector<net_command> sent = gameplay_commands(pair.online);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].type == net_command_type::give_up_hole);
}

TEST_CASE("completing a hole and the course is saved offline only") {
    const mode_pair pair = run_both(single_hole_course(), [](game_state& state) {
        state.ball->strokes = 2;
        complete_current_hole(state);
    });

    CHECK(round_finished(*pair.offline.round));
    CHECK(pair.offline.save.holes_completed == 1);
    const std::vector<std::string> completed{"fixture_hub"};
    CHECK(pair.offline.save.completed_course_ids == completed);
    CHECK(pair.offline.save_requested);
    CHECK(round_finished(*pair.online.round));
    CHECK(gameplay_commands(pair.online).empty());
}

TEST_CASE("no motion is sent for a round that just finished") {
    game_state state = in_mode(single_hole_course(), play_mode::online);
    state.ball->strokes = 2;
    complete_current_hole(state);
    REQUIRE(round_finished(*state.round));
    const std::size_t before = state.net_commands.size();

    // The round's results show: the player moves no more.
    sync_motion(state, 5.0f);
    send_motion_now(state);
    CHECK(state.net_commands.size() == before);
}

TEST_CASE("each mode shows and checks its own progress") {
    game_state state = started_game(fixture_hub_course());
    const course_world_collectible& lost_ball = state.world.collectibles[1];
    state.player.position = lost_ball.position;
    save_data online = state.online.progress;
    online.collected_ids.push_back(lost_ball.id);
    receive_online_progress(state, online);

    const auto collectible_in_reach = [&state] {
        const std::vector<interactable> in_reach = interactables_in_reach(state);
        return std::any_of(in_reach.begin(), in_reach.end(),
                           [](const interactable& thing) { return thing.kind == interactable_kind::collectible; });
    };
    CHECK(&active_progress(state) == &state.save);
    CHECK(collectible_in_reach());
    state.play = play_mode::online;
    state.online.account_id = 1;
    state.online.carts[1] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};
    CHECK(&active_progress(state) == &state.online.progress);
    CHECK(!collectible_in_reach());
}

TEST_CASE("the first online snapshot sets the starting xp without drops") {
    game_state state = in_mode(started_hole(), play_mode::online);
    save_data progress;
    add_skill_xp(progress.skills, "fitness", 5000);

    receive_online_progress(state, progress);

    CHECK(skill_xp(state.online.progress.skills, "fitness") == 5000);
    CHECK(state.xp_drops.empty());
    CHECK(state.pending_xp_drop_amounts["fitness"] == 0);
}

TEST_CASE("online progress from the server shows gained xp as drops and leaves the save alone") {
    game_state state = in_mode(started_hole(), play_mode::online);
    const std::string offline_save = json_of(state.save);
    const int threshold = state.tuning.xp_drops.min_visible_xp;
    receive_online_progress(state, save_data{});

    save_data progress = state.online.progress;
    add_skill_xp(progress.skills, "fitness", threshold + 3);
    receive_online_progress(state, progress);

    CHECK(skill_xp(state.online.progress.skills, "fitness") == threshold + 3);
    REQUIRE(state.xp_drops.size() == 1U);
    CHECK(state.xp_drops[0].skill_id == "fitness");
    CHECK(state.xp_drops[0].xp == threshold + 3);
    CHECK(json_of(state.save) == offline_save);

    receive_online_progress(state, progress);
    CHECK(state.xp_drops.size() == 1U);
    CHECK(state.xp_drops[0].xp == threshold + 3);
}

TEST_CASE("turning the stance at address is sent as motion") {
    game_state state = started_hole();
    state.play = play_mode::online;
    state.online.account_id = 1;
    state.online.carts[1] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};
    enter_addressing(state);
    for (int i = 0; i < 10; ++i) {
        update_game(state, game_input{}, 0.05f);
    }
    const std::size_t before = state.net_commands.size();

    game_input left;
    left.strafe_left_held = true;
    for (int i = 0; i < 100 && state.net_commands.size() == before; ++i) {
        update_game(state, left, 0.05f);
    }

    REQUIRE(state.net_commands.size() == before + 1);
    CHECK(state.net_commands.back().motion.mode == motion_mode::address);
    CHECK(near(state.net_commands.back().motion.yaw, state.address.setup.aim_angle, 0.0001f));
}

TEST_CASE("offline play never sends motion") {
    game_state state = started_hole();
    for (int i = 0; i < 20; ++i) {
        update_game(state, walk_forward(), 0.05f);
    }
    CHECK(state.net_commands.empty());
}

TEST_CASE("online motion is sent on intent changes, not every frame") {
    game_state state = started_hole();
    state.play = play_mode::online;
    state.online.account_id = 1;
    state.online.carts[1] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};

    update_game(state, game_input{}, 0.016f);
    REQUIRE(command_types(state) == std::vector<net_command_type>{net_command_type::motion});
    CHECK(state.net_commands[0].motion.mode == motion_mode::idle);

    for (int i = 0; i < 60; ++i) {
        update_game(state, game_input{}, 0.05f);
    }
    CHECK(state.net_commands.size() == 1U);

    update_game(state, walk_forward(), 0.016f);
    REQUIRE(state.net_commands.size() == 2U);
    const net_motion walking = state.net_commands[1].motion;
    CHECK(walking.mode == motion_mode::walk);
    CHECK(walking.speed == state.tuning.player.walk_speed);
    CHECK(walking.turn_rate == 0.0f);

    // Walking straight on: only the heartbeat, once 2 s have passed.
    for (int i = 0; i < 38; ++i) {
        update_game(state, walk_forward(), 0.05f);
    }
    CHECK(state.net_commands.size() == 2U);
    for (int i = 0; i < 3; ++i) {
        update_game(state, walk_forward(), 0.05f);
    }
    CHECK(state.net_commands.size() == 3U);
}

TEST_CASE("online motion never goes faster than the minimum interval") {
    game_state state = started_hole();
    state.play = play_mode::online;
    state.online.account_id = 1;
    state.online.carts[1] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};
    game_input left;
    left.turn_left_held = true;
    game_input right;
    right.turn_right_held = true;

    // Four seconds of turning back and forth every frame.
    for (int i = 0; i < 240; ++i) {
        update_game(state, i % 2 == 0 ? left : right, 1.0f / 60.0f);
    }

    const float max_per_second = 1.0f / state.tuning.net.motion_min_interval_seconds;
    CHECK(static_cast<float>(state.net_commands.size()) <= 4.0f * max_per_second + 1.0f);
    CHECK(state.net_commands.size() > 4U);
}

TEST_CASE("motion is corrected when extrapolation drifts too far") {
    const net_tuning tuning = test_net_tuning();
    net_motion sent;
    sent.mode = motion_mode::cart;
    sent.speed = 5.0f;
    const motion_sync_state sync{sent, 1.0f};

    net_motion on_track = sent;
    on_track.position = extrapolate_motion(sent, 1.0f) + glm::vec3(0.5f, 0.0f, 0.0f);
    CHECK(!should_send_motion(sync, on_track, tuning));

    net_motion drifted = on_track;
    drifted.position = extrapolate_motion(sent, 1.0f) + glm::vec3(1.5f, 0.0f, 0.0f);
    CHECK(should_send_motion(sync, drifted, tuning));

    const motion_sync_state just_sent{sent, 0.1f};
    CHECK(!should_send_motion(just_sent, drifted, tuning));
    CHECK(should_send_motion(motion_sync_state{}, sent, tuning));
}

TEST_CASE("extrapolated motion follows the yaw convention, straight and turning") {
    net_motion motion;
    motion.position = glm::vec3(1.0f, 2.0f, 3.0f);
    motion.yaw = 0.0f;
    motion.speed = 4.0f;
    CHECK(near(extrapolate_motion(motion, 2.0f), glm::vec3(1.0f, 2.0f, 11.0f), 0.0001f));

    // A quarter circle turning towards +X from facing +Z ends facing +X, one
    // radius along each axis.
    motion.turn_rate = glm::radians(90.0f);
    const float radius = motion.speed / motion.turn_rate;
    CHECK(near(extrapolate_motion(motion, 1.0f), glm::vec3(1.0f + radius, 2.0f, 3.0f + radius), 0.0001f));

    // Turning matches stepping the same rules the player moves by.
    glm::vec3 stepped = motion.position;
    float yaw = motion.yaw;
    const int steps = 10000;
    for (int i = 0; i < steps; ++i) {
        const float dt = 0.7f / steps;
        yaw += motion.turn_rate * dt;
        stepped += yaw_direction(yaw) * motion.speed * dt;
    }
    CHECK(near(extrapolate_motion(motion, 0.7f), stepped, 0.01f));
}

TEST_CASE("online, the server hears where the player stands right before teeing up") {
    game_state state = started_game(fixture_hub_course());
    state.play = play_mode::online;
    state.online.account_id = 1;
    state.online.carts[1] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};
    const glm::vec3 start = anchor_on_terrain(state.area, state.world.hole_starts[1].position);
    state.player.position = start;
    state.net_commands.clear();
    update_game(state, interact_input(), 0.016f);

    REQUIRE(state.net_commands.size() >= 2U);
    CHECK(state.net_commands[0].type == net_command_type::motion);
    CHECK(near(horizontal(state.net_commands[0].motion.position), horizontal(start), 0.01f));
    CHECK(state.net_commands[1].type == net_command_type::tee_up);
}

TEST_CASE("online motion pauses while a shot plays") {
    game_state state = started_hole();
    state.play = play_mode::online;
    state.online.account_id = 1;
    state.online.carts[1] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};
    hit_selected_club(state);
    REQUIRE(state.shot.has_value());
    state.net_commands.clear();
    for (int i = 0; i < 40; ++i) {
        update_game(state, game_input{}, 0.05f);
        if (!state.shot) {
            break;  // once it has played, motion may go again
        }
        for (const net_command& command : state.net_commands) {
            CHECK(command.type != net_command_type::motion);
        }
        state.net_commands.clear();
    }
}

TEST_CASE("I can light up while my shot plays, and the server hears it") {
    game_state state = started_hole();
    state.play = play_mode::online;
    state.online.account_id = 1;
    state.online.carts[1] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};
    hit_selected_club(state);
    REQUIRE(state.shot.has_value());
    state.net_commands.clear();
    game_input smoke;
    smoke.use_smokable = true;
    update_game(state, smoke, 0.016f);
    CHECK(state.smoking.has_value());
    const std::vector<net_command> sent = gameplay_commands(state);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].type == net_command_type::use_item);
}

TEST_CASE("a cart getting onto a road is an intent change") {
    const net_tuning tuning = test_net_tuning();
    net_motion off_road;
    off_road.mode = motion_mode::cart;
    off_road.speed = 10.0f;
    net_motion on_road = off_road;
    on_road.on_road = true;
    on_road.position = extrapolate_motion(off_road, 0.5f);
    CHECK(should_send_motion(motion_sync_state{off_road, 0.5f}, on_road, tuning));
    net_motion still_on_road = on_road;
    still_on_road.position = extrapolate_motion(on_road, 0.5f);
    CHECK(!should_send_motion(motion_sync_state{on_road, 0.5f}, still_on_road, tuning));
}

TEST_CASE("online stepping sideways is sent along the way I go, so others carry me on that way") {
    game_state state = started_hole();
    state.play = play_mode::online;
    state.online.account_id = 1;
    state.online.carts[1] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};
    state.player.yaw = 0.4f;
    for (int i = 0; i < 10; ++i) {
        update_game(state, game_input{}, 0.05f);
    }
    const std::size_t before = state.net_commands.size();

    game_input strafe;
    strafe.strafe_right_held = true;
    update_game(state, strafe, 0.05f);
    REQUIRE(state.net_commands.size() == before + 1);
    const net_motion sent = state.net_commands.back().motion;
    CHECK(sent.mode == motion_mode::walk);
    CHECK(near(sent.yaw, 0.4f - glm::half_pi<float>(), 0.0001f));
    CHECK(near(sent.speed, state.tuning.player.walk_speed));

    for (int i = 0; i < 10; ++i) {
        update_game(state, strafe, 0.05f);
    }
    CHECK(near(horizontal(extrapolate_motion(sent, 0.5f)), horizontal(state.player.position), 0.001f));
    CHECK(near(state.player.yaw, 0.4f));
}

TEST_CASE("online turning with the mouse while standing still is sent once it is off far enough") {
    game_state state = started_hole();
    state.play = play_mode::online;
    state.online.account_id = 1;
    state.online.carts[1] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};
    for (int i = 0; i < 10; ++i) {
        update_game(state, game_input{}, 0.05f);
    }
    const std::size_t before = state.net_commands.size();

    game_input nudge;
    nudge.look_yaw = state.tuning.net.motion_correction_yaw * 0.6f;
    update_game(state, nudge, 0.05f);
    CHECK(state.net_commands.size() == before);
    update_game(state, nudge, 0.05f);
    REQUIRE(state.net_commands.size() == before + 1);
    CHECK(near(state.net_commands.back().motion.yaw, state.player.yaw, 0.0001f));
}
