#include "doctest.h"

#include "game/course_session.h"
#include "game/game_state.h"
#include "game/golf_bag.h"
#include "game/mode_dispatch.h"
#include "game/progression.h"
#include "game/swing.h"
#include "game/text_ids.h"

#include "test_support.h"

#include <cmath>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

namespace {
int xp_of(const game_state& state, const std::string& skill) {
    return skill_xp(state.save.skills, skill);
}
}

TEST_CASE("walking forward moves the player and turning changes yaw") {
    game_state state = started_hole();
    const glm::vec3 start = state.player.position;
    const float start_yaw = state.player.yaw;

    game_input input;
    input.forward_held = true;
    input.turn_left_held = true;
    update_game(state, input, 0.05f);

    CHECK(glm::length(state.player.position - start) > 0.0f);
    CHECK(state.player.yaw > start_yaw);
    CHECK(state.mode == game_mode::walking);
}

TEST_CASE("walking follows the terrain height") {
    game_state state = started_hole();
    hole_data hole = straight_hole(glm::vec3(0.0f, 3.0f, 0.0f), glm::vec3(0.0f, 3.0f, 20.0f), 8.0f);
    hole.tee_box = false;  // the ground levelled round it would reach here
    play_hole(state, hole);
    state.player.position = glm::vec3(0.0f, 0.0f, 5.0f);
    state.player.yaw = 0.0f;

    game_input input;
    input.forward_held = true;
    update_game(state, input, 0.016f);

    CHECK(near(state.player.position.y, 3.0f));
}

TEST_CASE("at the wheel forward drives the cart, the player in its seat, and letting go slows it") {
    game_state state = started_hole();
    sit_in_cart(state);
    const glm::vec3 start = state.cart.pose.position;

    game_input input;
    input.forward_held = true;
    update_game(state, input, 0.05f);
    update_game(state, input, 0.05f);

    CHECK(state.mode == game_mode::walking);
    CHECK(driving_cart(state));
    CHECK(my_cart_speed(state) > 0.0f);
    CHECK(glm::length(state.cart.pose.position - start) > 0.0f);
    CHECK(near(horizontal(state.player.position), horizontal(seat_position(state.cart.pose, cart_seat::driver, state.tuning.cart)),
               0.0001f));

    const float moving = my_cart_speed(state);
    update_game(state, game_input{}, 0.05f);
    CHECK(my_cart_speed(state) < moving);
    CHECK(driving_cart(state));
}

TEST_CASE("interacting at the wheel steps out instead of starting a shot, the cart left where it stands") {
    game_state state = started_hole();
    sit_in_cart(state);
    const cart_pose parked = state.cart.pose;

    update_game(state, interact_input(), 0.016f);
    CHECK(state.ride.has_value());
    CHECK(!driving_cart(state));
    for (int i = 0; i < 60 && state.ride; ++i) {
        update_game(state, game_input{}, 0.05f);
    }

    CHECK(on_foot(state));
    CHECK(state.mode == game_mode::walking);
    CHECK(state.ball->strokes == 0);
    CHECK(near(state.cart.pose.position, parked.position));
    CHECK(near(horizontal(state.player.position),
               horizontal(step_out_position(parked, cart_seat::driver, state.tuning.cart)), 0.0001f));
}

TEST_CASE("leaving walking mode stands the player up, the cart left where it is") {
    game_state state = started_hole();
    sit_in_cart(state);
    state.cart.motion.velocity = glm::vec2(0.0f, 9.0f);
    const glm::vec3 parked = state.cart.pose.position;
    step_up_to_ball(state);

    update_game(state, game_input{}, 0.016f);

    CHECK(state.mode == game_mode::addressing);
    CHECK(on_foot(state));
    CHECK(my_cart_speed(state) == 0.0f);
    CHECK(near(state.cart.pose.position, parked));
}

TEST_CASE("walking earns fitness xp but driving the cart does not") {
    game_state walker = started_hole();
    game_input walk;
    walk.forward_held = true;
    for (int i = 0; i < 40; ++i) {
        update_game(walker, walk, 0.05f);
    }
    CHECK(xp_of(walker, walker.rewards.walking.skill_id) > 0);

    game_state driver = started_hole();
    sit_in_cart(driver);
    game_input drive;
    drive.forward_held = true;
    for (int i = 0; i < 40; ++i) {
        update_game(driver, drive, 0.05f);
    }
    CHECK(driving_cart(driver));
    CHECK(xp_of(driver, driver.rewards.walking.skill_id) == 0);
}

TEST_CASE("what I smoke and what I drink play together, each for its use, and end on their own") {
    game_state state = started_hole();
    const item_definition& cigarette = *state.items.find(state.default_loadout.smokable);
    const item_definition& beer = *state.items.find(state.default_loadout.drinkable);
    REQUIRE(cigarette.use->xp_per_use.has_value());
    const xp_reward smoke_xp = *cigarette.use->xp_per_use;

    game_input smoke;
    smoke.use_smokable = true;
    update_game(state, smoke, 0.016f);
    REQUIRE(state.smoking.has_value());
    CHECK(state.smoking->item == cigarette.id);
    CHECK(!state.drinking.has_value());
    CHECK(xp_of(state, smoke_xp.skill_id) == smoke_xp.xp);
    REQUIRE(!state.audio_events.empty());
    CHECK(state.audio_events.back().type == audio_event_type::item_use);
    CHECK(state.audio_events.back().sound == cigarette.use->sound);

    game_input drink;
    drink.use_drinkable = true;
    update_game(state, drink, 0.016f);
    REQUIRE(state.drinking.has_value());
    CHECK(state.drinking->item == beer.id);
    CHECK(state.smoking.has_value());
    CHECK(state.smoking->elapsed > state.drinking->elapsed);

    // A use does not restart while it plays (the server refuses it too).
    update_game(state, smoke, 0.016f);
    CHECK(near(state.smoking->elapsed, 0.048f, 0.0001f));
    CHECK(xp_of(state, smoke_xp.skill_id) == smoke_xp.xp);

    const float longest = std::max(cigarette.use->seconds_per_use, beer.use->seconds_per_use);
    for (float waited = 0.0f; waited < longest + 0.1f; waited += 0.05f) {
        update_game(state, game_input{}, 0.05f);
    }
    CHECK(!state.smoking.has_value());
    CHECK(!state.drinking.has_value());

    update_game(state, smoke, 0.016f);
    CHECK(state.smoking.has_value());
    CHECK(xp_of(state, smoke_xp.skill_id) == 2 * smoke_xp.xp);
}

TEST_CASE("an item's timed effect raises XP while it runs, and walking speed by its bucket") {
    game_state state = started_hole();
    item_effect smoker;
    smoker.target = std::string(effect_target_xp_prefix) + state.rewards.shot.skill_id;
    smoker.bucket = effect_bucket::increased;
    smoker.value = 1.0f;
    smoker.duration = effect_duration::seconds;
    smoker.seconds = 30.0f;
    const std::int64_t now = shot_unix_ms(state);
    state.effects.push_back(active_effect{item_source("lucky_charm"), smoker, now, now + 30000});
    const int before = xp_of(state, state.rewards.shot.skill_id);
    record_shot(state, shot_setup{});
    CHECK(xp_of(state, state.rewards.shot.skill_id) - before == 2 * state.rewards.shot.xp);
    // Once it has run out, XP is as it was.
    state.local_unix_ms += 31000;
    record_shot(state, shot_setup{});
    CHECK(xp_of(state, state.rewards.shot.skill_id) - before == 3 * state.rewards.shot.xp);

    item_effect quicker;
    quicker.target = effect_target_walk_speed;
    quicker.bucket = effect_bucket::flat;
    quicker.value = 1.0f;
    quicker.duration = effect_duration::seconds;
    quicker.seconds = 30.0f;
    state.effects.push_back(active_effect{item_source("shoes"), quicker, shot_unix_ms(state), shot_unix_ms(state) + 30000});
    game_input forward;
    forward.forward_held = true;
    update_game(state, forward, 0.05f);
    CHECK(near(state.player.speed, state.tuning.player.walk_speed + 1.0f, 0.0001f));
}

TEST_CASE("interacting far from the ball does nothing") {
    game_state state = started_hole();
    state.player.position += glm::vec3(20.0f, 0.0f, 0.0f);

    update_game(state, interact_input(), 0.016f);

    CHECK(state.mode == game_mode::walking);
}

TEST_CASE("F near the ball steps up to it at the club's stock setup, looking at the target") {
    game_state state = started_hole();
    const float facing = state.player.yaw;

    enter_addressing(state);
    REQUIRE(state.mode == game_mode::addressing);
    const club_definition& club = state.clubs[state.selected_club];
    const shot_setup& setup = state.address.setup;
    CHECK(setup.club_id == club.id);
    CHECK(near(setup.aim_angle, wrap_angle(facing), 0.0001f));
    CHECK(setup.face_open == 0.0f);
    CHECK(setup.ball_position == club.spec.stock_ball_position);
    CHECK(setup.backswing == club.spec.stock_backswing);
    CHECK(setup.ball_start == state.ball->position);
    CHECK(near(state.address.look.yaw, target_look(state.tuning.camera).yaw, 0.0001f));
    CHECK(!state.address.swing_elapsed.has_value());
}

TEST_CASE("the downswing strikes the ball at impact, on the club's tempo, not before") {
    for (const bool putter : {false, true}) {
        game_state state = started_hole();
        if (putter) {
            state.selected_club = state.clubs.size() - 1;
            REQUIRE(state.clubs[state.selected_club].club_class == "putter");
        }
        const club_definition& club = state.clubs[state.selected_club];
        const float impact = swing_tempo_for(club, state.tuning.swing).down_seconds;
        address_looking_down(state);
        start_swing_on_time(state);
        REQUIRE(state.address.swing_elapsed.has_value());

        float elapsed = 0.0f;
        while (elapsed + 0.02f < impact) {
            update_game(state, game_input{}, 0.01f);
            elapsed += 0.01f;
            CHECK(state.mode == game_mode::addressing);
        }
        CHECK(state.ball->strokes == 0);
        CHECK(!state.shot.has_value());
        // Mid-swing nothing turns the setup or steps away.
        game_input meddle = interact_input();
        meddle.cancel = true;
        meddle.strafe_left_held = true;
        const shot_setup before = state.address.setup;
        update_game(state, meddle, 0.0f);
        CHECK(state.mode == game_mode::addressing);
        CHECK(state.address.setup.aim_angle == before.aim_angle);

        update_game(state, game_input{}, 0.05f);
        CHECK(state.mode == game_mode::following_shot);
        CHECK(state.ball->strokes == 1);
    }
    // A putt takes its own, slower tempo.
    const game_state state = started_hole();
    const swing_tempo full = swing_tempo_for(state.clubs.front(), state.tuning.swing);
    const swing_tempo putt = swing_tempo_for(state.clubs.back(), state.tuning.swing);
    CHECK(putt.back_seconds / putt.down_seconds < full.back_seconds / full.down_seconds);
}

TEST_CASE("addressing puts the player on the left of the ball") {
    game_state state = started_hole();
    state.player.yaw = 0.0f;

    enter_addressing(state);

    CHECK(state.mode == game_mode::addressing);
    CHECK(state.player.position.x > state.ball->position.x);
    CHECK(near(state.player.position.y, terrain_height(state.area, state.player.position)));
    // Out to the side by the stance's distance from the ball.
    const glm::vec3 side = yaw_left(yaw_direction(state.address.setup.aim_angle));
    CHECK(near(glm::dot(state.player.position - state.ball->position, side),
               state.tuning.lies.stance_ball_distance_meters / state.tuning.scale.meters_per_world_unit, 0.001f));

    // A left-hander stands on the other side.
    game_state lefty = started_hole();
    lefty.player.yaw = 0.0f;
    lefty.hand = handedness::left;
    enter_addressing(lefty);
    CHECK(lefty.address.setup.hand == handedness::left);
    CHECK(lefty.player.position.x < lefty.ball->position.x);
}

TEST_CASE("a held dial key steps once, then repeats faster the longer it is held") {
    game_state state = started_hole();
    enter_addressing(state);
    const float step = glm::radians(state.tuning.setup.aim_step_degrees);
    game_input hold;
    hold.strafe_left_held = true;
    const auto turned_over = [&](const float seconds) {
        const float before = state.address.setup.aim_angle;
        for (float t = 0.0f; t < seconds - 0.0001f; t += 0.01f) {
            update_game(state, hold, 0.01f);
        }
        return wrap_angle(state.address.setup.aim_angle - before);
    };
    // Pressed: one step, and nothing more until it repeats.
    CHECK(near(turned_over(0.01f), step, 0.0001f));
    CHECK(near(turned_over(state.tuning.setup.repeat_delay_seconds - 0.05f), 0.0f, 0.0001f));
    const float early = turned_over(0.3f);
    const float later = turned_over(0.3f);
    CHECK(early > 0.0f);
    CHECK(later > early);
    // Let go and pressed again: a single step again.
    update_game(state, game_input{}, 0.01f);
    CHECK(near(turned_over(0.01f), step, 0.0001f));
    // D turns it the other way.
    game_input right;
    right.strafe_right_held = true;
    const float before = state.address.setup.aim_angle;
    update_game(state, game_input{}, 0.01f);
    update_game(state, right, 0.01f);
    CHECK(near(wrap_angle(state.address.setup.aim_angle - before), -step, 0.0001f));
}


TEST_CASE("cancel returns shot setup to walking") {
    game_state state = started_hole();
    enter_addressing(state);

    game_input cancel;
    cancel.cancel = true;
    update_game(state, cancel, 0.016f);

    CHECK(state.mode == game_mode::walking);
    CHECK(!state.address.swing_elapsed.has_value());
}

TEST_CASE("teeing up leaves me facing where I faced, not lined up with the hole") {
    game_state state = started_game(fixture_hub_course());
    state.player.yaw = wrap_angle(yaw_towards(state.holes.front().tee_position, state.holes.front().pin_position) + 1.0f);
    const float facing = state.player.yaw;

    REQUIRE(tee_up(state, 0, false));

    CHECK(state.player.yaw == facing);
    enter_addressing(state);
    CHECK(near(state.address.setup.aim_angle, facing, 0.0001f));
}

TEST_CASE("stepping back up to my ball keeps the setup I left, aimed where I face; a club swap forgets it") {
    game_state state = started_hole();
    enter_addressing(state);
    const club_definition& club = state.clubs[state.selected_club];
    const setup_limits limits = setup_limits_for(club, state.tuning.setup);
    shot_setup flop = state.address.setup;
    flop.face_open = limits.face_open_max;
    flop.ball_position = limits.ball_position_max;
    flop.backswing = limits.backswing_min;
    state.address.setup = flop;
    game_input cancel;
    cancel.cancel = true;
    update_game(state, cancel, 0.016f);
    REQUIRE(state.mode == game_mode::walking);

    // Off reading the green and back, facing another way.
    state.player.yaw = wrap_angle(state.player.yaw + 1.0f);
    const float facing = state.player.yaw;
    enter_addressing(state);
    REQUIRE(state.mode == game_mode::addressing);
    CHECK(state.address.setup.face_open == flop.face_open);
    CHECK(state.address.setup.ball_position == flop.ball_position);
    CHECK(state.address.setup.backswing == flop.backswing);
    CHECK(near(state.address.setup.aim_angle, facing, 0.0001f));

    // Another ball, even with the same club, starts from stock.
    update_game(state, cancel, 0.016f);
    state.kept_setup->ball_start += glm::vec3(1.0f, 0.0f, 0.0f);
    enter_addressing(state);
    CHECK(state.address.setup.face_open == 0.0f);
    CHECK(state.address.setup.backswing == club.spec.stock_backswing);

    // A club taken from the bag forgets it.
    state.address.setup = flop;
    update_game(state, cancel, 0.016f);
    REQUIRE(state.kept_setup.has_value());
    state.player.position = bag_position(state) - yaw_direction(state.cart.pose.yaw) * 0.5f;
    open_club_picker(state);
    REQUIRE(state.picker.has_value());
    game_input choose;
    choose.picker_steps = state.selected_club == 0 ? -1 : 1;
    update_game(state, choose, 0.02f);
    update_game(state, interact_input(), 0.02f);
    CHECK(state.clubs[state.selected_club].id != club.id);
    CHECK(!state.kept_setup.has_value());
}

TEST_CASE("hitting launches the ball, counts a stroke and awards swing xp once") {
    game_state state = started_hole();
    hit_selected_club(state);

    CHECK(state.mode == game_mode::following_shot);
    CHECK(state.ball->strokes == 1);
    REQUIRE(state.shot.has_value());
    CHECK(state.shot->result.duration > 0.0f);
    CHECK(state.shot_start_position != glm::vec3(0.0f));
    CHECK(xp_of(state, state.rewards.shot.skill_id) == state.rewards.shot.xp);

    const glm::vec3 launched = state.ball->position;
    update_game(state, game_input{}, 0.016f);
    CHECK(glm::length(state.ball->position - launched) > 0.0f);
}

TEST_CASE("the camera lets go once the ball has rolled a little, and the moving ball can't be played") {
    // The fixture's drive stops within the roll of where it lands: followed to the end.
    game_state drive = started_hole();
    hit_selected_club(drive);
    REQUIRE(drive.shot.has_value());
    CHECK(drive.shot->follow_seconds == drive.shot->result.duration);

    // A shot that hops once and rolls on 8 m along the ground.
    game_state state = started_hole();
    const float per_meter = 1.0f / state.tuning.scale.meters_per_world_unit;
    const float roll = state.tuning.camera.follow_roll_meters * per_meter;
    const glm::vec3 start = state.ball->position;
    const float interval = static_cast<float>(shot_steps_per_trajectory_point) * shot_step_seconds;
    const float bounce = 0.5f;
    const float stops = 2.0f;
    shot_result result;
    for (float time = 0.0f; time <= stops + 0.5f * interval; time += interval) {
        const float hop = time < bounce ? time * (bounce - time) * 4.0f : 0.0f;
        const float left = time < bounce ? 1.0f : 1.0f - (time - bounce) / (stops - bounce);
        const float rolling = 1.0f - left * left;
        result.trajectory.push_back(start + glm::vec3(0.0f, hop * per_meter, (2.0f * time + 8.0f * rolling) * per_meter));
    }
    result.duration = static_cast<float>(result.trajectory.size() - 1) * interval;
    result.rest_position = result.trajectory.back();
    result.events.push_back(shot_event{bounce, shot_event_kind::land, terrain_material::fairway});
    play_shot(state, result);
    REQUIRE(state.shot.has_value());
    CHECK(state.shot->follow_seconds > bounce);
    CHECK(state.shot->follow_seconds < result.duration);
    const float rolled = horizontal_distance(shot_position_at(result, state.shot->follow_seconds),
                                             shot_position_at(result, bounce));
    CHECK(rolled >= roll);
    CHECK(rolled <= roll * 1.2f);

    while (state.mode == game_mode::following_shot) {
        update_game(state, game_input{}, 0.02f);
    }
    REQUIRE(state.shot.has_value());
    CHECK(state.shot->elapsed >= state.shot->follow_seconds);

    // Walking again while it rolls: I move, but standing over it does nothing.
    const glm::vec3 stood = state.player.position;
    game_input forward;
    forward.forward_held = true;
    update_game(state, forward, 0.02f);
    CHECK(horizontal_distance(state.player.position, stood) > 0.0f);
    state.player.position = state.ball->position;
    tap_interact(state, 0.02f);
    CHECK(state.mode == game_mode::walking);
    CHECK(state.shot.has_value());

    while (state.shot) {
        update_game(state, game_input{}, 0.02f);
    }
    state.player.position = state.ball->position;
    tap_interact(state, 0.02f);
    CHECK(state.mode == game_mode::addressing);
}

namespace {
// A shot flown straight along +z for `meters`, ending where it comes down
// (in sand: no roll-out, so the camera follows it to the end).
shot_result straight_flight(const game_state& state, const float meters) {
    const float per_meter = 1.0f / state.tuning.scale.meters_per_world_unit;
    const float interval = static_cast<float>(shot_steps_per_trajectory_point) * shot_step_seconds;
    const glm::vec3 start = state.ball->position;
    shot_result result;
    const int points = 40;
    for (int i = 0; i <= points; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(points);
        result.trajectory.push_back(start + glm::vec3(0.0f, 4.0f * t * (1.0f - t) * 10.0f * per_meter, t * meters * per_meter));
    }
    result.duration = static_cast<float>(points) * interval;
    result.rest_position = result.trajectory.back();
    result.events.push_back(shot_event{result.duration, shot_event_kind::land, terrain_material::bunker});
    return result;
}

float facing_error(const game_state& state, const glm::vec3& at) {
    return std::abs(wrap_angle(state.player.yaw - yaw_towards(state.player.position, at)));
}
}

TEST_CASE("a shot that stops where it lands hands the view over facing my ball") {
    game_state state = started_hole();
    const shot_result plugged = straight_flight(state, 30.0f);
    state.player.yaw = yaw_towards(plugged.trajectory.back(), state.player.position);
    play_shot(state, plugged);
    while (state.shot) {
        update_game(state, game_input{}, 0.02f);
    }
    CHECK(state.mode == game_mode::walking);
    CHECK(facing_error(state, plugged.rest_position) < 0.01f);
}

TEST_CASE("a ball lost in water hands the view over facing where it went in") {
    game_state state = started_hole();
    shot_result lost = straight_flight(state, 30.0f);
    lost.lost = true;
    lost.rest_position = lost.trajectory.front();
    lost.penalty_strokes = 1;
    const glm::vec3 went_in = lost.trajectory.back();
    state.player.yaw = yaw_towards(went_in, state.player.position);
    play_shot(state, lost);
    while (state.shot) {
        update_game(state, game_input{}, 0.02f);
    }
    CHECK(state.mode == game_mode::walking);
    CHECK(state.ball->position == lost.rest_position);
    CHECK(facing_error(state, went_in) < 0.01f);
}

TEST_CASE("moving or acting takes over from the shot camera, and the ball plays on") {
    const auto taken_over_by = [](const game_input& input) -> float {
        game_state state = started_hole();
        play_shot(state, straight_flight(state, 30.0f));
        update_game(state, game_input{}, 0.02f);
        CHECK(state.mode == game_mode::following_shot);
        const glm::vec3 stood = state.player.position;
        update_game(state, input, 0.02f);
        CHECK(state.mode == game_mode::walking);
        CHECK(state.shot.has_value());
        const std::size_t drawn = state.my_flight_line.points.size();
        CHECK(drawn >= 2);  // the flight line outlives the shot camera
        update_game(state, game_input{}, 0.1f);
        CHECK(state.my_flight_line.points.size() > drawn);
        return horizontal_distance(state.player.position, stood);
    };
    game_input walk;
    walk.forward_held = true;
    CHECK(taken_over_by(walk) > 0.0f);  // the step is taken that same frame
    game_input jump;
    jump.jump = true;
    taken_over_by(jump);
    game_input turn;
    turn.turn_left_held = true;
    taken_over_by(turn);

    // Doing nothing, or lighting a smoke, keeps watching.
    game_state state = started_hole();
    play_shot(state, straight_flight(state, 30.0f));
    game_input smoke;
    smoke.use_smokable = true;
    update_game(state, smoke, 0.02f);
    update_game(state, game_input{}, 0.02f);
    CHECK(state.mode == game_mode::following_shot);
}

TEST_CASE("overlays show only while held, the rangefinder in a cart too") {
    game_state state = started_hole();

    game_input input;
    input.rangefinder_held = true;
    input.course_map_held = true;
    input.scorecard_held = true;
    input.skills_panel_held = true;
    update_game(state, input, 0.016f);
    CHECK(state.rangefinder_active);
    CHECK(state.course_map_active);
    CHECK(state.scorecard_active);
    CHECK(state.skills_panel_active);

    update_game(state, game_input{}, 0.016f);
    CHECK(!state.rangefinder_active);
    CHECK(!state.course_map_active);
    CHECK(!state.scorecard_active);
    CHECK(!state.skills_panel_active);

    sit_in_cart(state);
    update_game(state, input, 0.016f);
    CHECK(state.rangefinder_active);

    game_state addressing = started_hole();
    enter_addressing(addressing);
    update_game(addressing, input, 0.016f);
    CHECK(!addressing.rangefinder_active);
    CHECK(!addressing.course_map_active);
    CHECK(addressing.skills_panel_active);
}

TEST_CASE("xp drops pool small gains and every award of one skill is its own drop") {
    game_state state = started_hole();
    const int threshold = state.tuning.xp_drops.min_visible_xp;
    REQUIRE(threshold > 1);
    state.play = play_mode::online;
    receive_online_progress(state, save_data{});
    const auto gain = [&state](const int xp) {
        save_data progress = state.online.progress;
        add_skill_xp(progress.skills, "fitness", xp);
        receive_online_progress(state, progress);
    };

    gain(1);
    CHECK(skill_xp(state.online.progress.skills, "fitness") == 1);
    CHECK(state.xp_drops.empty());

    gain(threshold - 1);
    REQUIRE(state.xp_drops.size() == 1U);
    CHECK(state.xp_drops[0].xp == threshold);

    update_xp_drops(state, 0.5f);
    gain(threshold);
    REQUIRE(state.xp_drops.size() == 2U);
    CHECK(state.xp_drops[0].skill_id == "fitness");
    CHECK(state.xp_drops[1].skill_id == "fitness");
    CHECK(state.xp_drops[0].xp == threshold);
    CHECK(state.xp_drops[1].xp == threshold);
    CHECK(state.xp_drops[0].age == 0.5f);
    CHECK(state.xp_drops[1].age == 0.0f);

    update_xp_drops(state, state.tuning.xp_drops.lifetime_seconds - 0.49f);
    CHECK(state.xp_drops.size() == 1U);
    update_xp_drops(state, 0.5f);
    CHECK(state.xp_drops.empty());
}

TEST_CASE("a shot lost in water costs a stroke and is played again from where it was hit") {
    game_state state = started_hole();
    const glm::vec3 start = state.ball->position;
    const glm::vec3 pond = start + glm::vec3(0.0f, -1.0f, 30.0f);
    state.ball->strokes = 1;
    shot_result lost;
    lost.rest_position = start;
    lost.duration = 0.1f;
    lost.trajectory = {start, pond};
    lost.lost = true;
    lost.penalty_strokes = 1;
    play_shot(state, lost);
    for (int i = 0; i < 20 && state.shot; ++i) {
        update_game(state, game_input{}, 0.02f);
    }
    CHECK(!state.shot.has_value());
    CHECK(state.ball->strokes == 2);  // the shot was 1; the next one is played as 3
    CHECK(near(state.ball->position, start, 0.001f));
    REQUIRE(state.notice.has_value());
    CHECK(state.notice->text_key == text_hud_water_penalty);
}
