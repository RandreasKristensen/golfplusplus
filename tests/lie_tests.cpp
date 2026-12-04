#include "doctest.h"

#include "game/delivery.h"
#include "game/shot_simulation.h"
#include "physics/vector_math.h"

#include "test_support.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

namespace {
const club_definition& club_labelled(const std::string& label) {
    const std::vector<club_definition>& clubs = shipped_content().clubs;
    return *std::find_if(clubs.begin(), clubs.end(), [&label](const club_definition& club) { return club.label == label; });
}

launch_conditions struck_from(const std::string& label, const ball_on_lie& on) {
    return club_strike(club_labelled(label), stock_swing(club_labelled(label), shipped_content().tuning, 1.0f, (on).lie, 0.0f), on, shipped_content().tuning).launch;
}

ball_on_lie on_stance(const float ball_above_feet_degrees, const float uphill_degrees) {
    return ball_on_lie{ball_lie::fairway,
                       stance_slope{glm::radians(ball_above_feet_degrees), glm::radians(uphill_degrees)}, 0.0f};
}
}

namespace {
// How far a fairway `label` club's face turns left of its stock face at `ball_above_feet_degrees`, and the stock loft.
struct face_turn {
    float turned = 0.0f;
    float loft = 0.0f;
};

face_turn face_turned_at(const std::string& label, const float ball_above_feet_degrees) {
    const game_tuning& tuning = shipped_content().tuning;
    const club_definition& club = club_labelled(label);
    const delivery stock = club_delivery(club, setup_dialled(club, 0.0f, 1.0f, 0.0f, club.spec.stock_ball_position), tuning.swing);
    const delivery above = lie_delivery(stock, club, on_stance(ball_above_feet_degrees, 0.0f), 1.0f,
                                        tuning.scale.ball_physics_radius_meters, tuning.lies);
    return face_turn{above.face - stock.face, stock.dynamic_loft};
}
}

TEST_CASE("a ball above the feet turns the face left by atan(tan(loft) sin(the share of the slope)), more with more loft, and draws") {
    const game_tuning& tuning = shipped_content().tuning;
    const float played_tilt = tuning.lies.stance_tilt_share * glm::radians(10.0f);
    float turned_before = 0.0f;
    for (const char* label : {"5I", "9I"}) {
        const face_turn turn = face_turned_at(label, 10.0f);
        CHECK(near(turn.turned, std::atan(std::tan(turn.loft) * std::sin(played_tilt)), 0.0005f));
        // Less than the whole slope's turn, which a share of 1 would give.
        CHECK(turn.turned < 0.95f * std::atan(std::tan(turn.loft) * std::sin(glm::radians(10.0f))));
        CHECK(turn.turned > turned_before);
        turned_before = turn.turned;
    }
    // Starts left and curves left for a right-hander; below the feet, right.
    const launch_conditions above = struck_from("9I", on_stance(10.0f, 0.0f));
    const launch_conditions below = struck_from("9I", on_stance(-10.0f, 0.0f));
    CHECK(above.direction > 0.0f);
    CHECK(above.spin_axis_tilt > 0.0f);
    CHECK(below.direction < 0.0f);
    CHECK(below.spin_axis_tilt < 0.0f);
}

TEST_CASE("a pitching wedge with the ball 10 degrees above the feet turns its face near the coaching figure, about 5 degrees left") {
    // Coaching data from TrackMan sessions: about 5 degrees, as golfers adjust posture. The stance share is set
    // so the shipped pitching wedge matches it.
    const float turned = glm::degrees(face_turned_at("PW", 10.0f).turned);
    CHECK(turned > 4.0f);
    CHECK(turned < 6.0f);
}

TEST_CASE("an uphill stance launches the ball higher and a downhill one lower by the share of the slope, with the same spin") {
    const float share = shipped_content().tuning.lies.stance_tilt_share;
    const launch_conditions flat = struck_from("7I", on_stance(0.0f, 0.0f));
    const launch_conditions up = struck_from("7I", on_stance(0.0f, 5.0f));
    const launch_conditions down = struck_from("7I", on_stance(0.0f, -5.0f));
    const float gain = glm::radians(share * 5.0f);
    CHECK(up.launch_angle > flat.launch_angle + gain - glm::radians(1.0f));
    CHECK(up.launch_angle < flat.launch_angle + gain + glm::radians(1.0f));
    CHECK(down.launch_angle < flat.launch_angle - gain + glm::radians(1.0f));
    CHECK(down.launch_angle > flat.launch_angle - gain - glm::radians(1.0f));
    CHECK(near(up.spin, flat.spin, flat.spin * 0.001f));
    CHECK(near(down.ball_speed, flat.ball_speed, flat.ball_speed * 0.001f));
}

TEST_CASE("a slope past the largest stance plays as the largest, and a smaller one moves the start line by the share") {
    const game_tuning& tuning = shipped_content().tuning;
    const lie_tuning& lies = tuning.lies;
    const float most = lies.max_stance_degrees;
    const club_definition& club = club_labelled("9I");
    const delivery stock = club_delivery(club, setup_dialled(club, 0.0f, 1.0f, 0.0f, club.spec.stock_ball_position), tuning.swing);
    const float radius = tuning.scale.ball_physics_radius_meters;
    for (const float sign : {1.0f, -1.0f}) {
        const ball_on_lie steep = on_stance(sign * 40.0f, sign * 40.0f);
        const ball_on_lie capped = on_stance(sign * most, sign * most);
        const delivery steep_delivery = lie_delivery(stock, club, steep, 1.0f, radius, lies);
        const delivery capped_delivery = lie_delivery(stock, club, capped, 1.0f, radius, lies);
        CHECK(steep_delivery.face == capped_delivery.face);
        CHECK(steep_delivery.dynamic_loft == capped_delivery.dynamic_loft);
        CHECK(steep_delivery.attack == capped_delivery.attack);
        CHECK(lie_contact_for(steep, lies).ground_slope == lie_contact_for(capped, lies).ground_slope);
        CHECK(std::abs(lie_contact_for(steep, lies).ground_slope) == lies.stance_tilt_share * glm::radians(most));
        CHECK(struck_from("9I", steep).launch_angle == struck_from("9I", capped).launch_angle);
        CHECK(struck_from("9I", steep).direction == struck_from("9I", capped).direction);
    }
    // 10 degrees starts where the whole slope of share x 10 degrees would.
    game_tuning whole = tuning;
    whole.lies.stance_tilt_share = 1.0f;
    const auto started = [&](const game_tuning& rules, const float degrees) {
        const ball_on_lie on = on_stance(degrees, 0.0f);
        return club_strike(club, stock_swing(club, rules, 1.0f, on.lie, 0.0f), on, rules).launch.direction;
    };
    const float flat_start = started(tuning, 0.0f);
    const float moved = started(tuning, 10.0f) - flat_start;
    CHECK(moved > glm::radians(0.5f));
    CHECK(near(moved, started(whole, lies.stance_tilt_share * 10.0f) - flat_start, glm::radians(0.01f)));
    CHECK(moved < 0.95f * (started(whole, 10.0f) - flat_start));
}

TEST_CASE("a sand wedge from a bunker bank steeper than anyone stands on launches up, as from the steepest stance") {
    const float most = glm::radians(shipped_content().tuning.lies.max_stance_degrees);
    const launch_conditions flat = struck_from("SW", ball_on_lie{ball_lie::bunker, {}, 0.0f});
    for (const float below : {0.0f, 1.0f}) {
        for (const float up : {0.0f, 1.0f}) {
            const stance_slope bank{-below * glm::radians(30.0f), up * glm::radians(30.0f)};
            const stance_slope steepest{-below * most, up * most};
            const launch_conditions banked = struck_from("SW", ball_on_lie{ball_lie::bunker, bank, 0.0f});
            const launch_conditions capped = struck_from("SW", ball_on_lie{ball_lie::bunker, steepest, 0.0f});
            CHECK(banked.launch_angle > 0.0f);
            CHECK(banked.launch_angle == capped.launch_angle);
            CHECK(banked.direction == capped.direction);
            // Below the feet it keeps its push, which the start line shows.
            CHECK((below > 0.0f) == (banked.direction < flat.direction - glm::radians(1.0f)));
        }
    }
}

TEST_CASE("a stance's slope is the ground under the feet against the ground under the ball") {
    const game_tuning& tuning = shipped_content().tuning;
    // Rising one in ten towards the pin.
    const play_area area = hole_area(straight_hole(glm::vec3(0.0f), glm::vec3(0.0f, 12.0f, 120.0f), 30.0f), tuning);
    const glm::vec3 ball = resting_ball_position(area, glm::vec3(0.0f, 0.0f, 60.0f), tuning.scale.ball_physics_radius_meters);
    REQUIRE(lie_at(area, ball) != ball_lie::tee);
    const float grade = std::atan(0.1f);
    const float tolerance = glm::radians(1.0f);

    const stance_slope towards = stance_at(area, ball, 0.0f, handedness::right, tuning);
    CHECK(near(towards.uphill, grade, tolerance));
    CHECK(near(towards.ball_above_feet, 0.0f, tolerance));
    const stance_slope away = stance_at(area, ball, glm::pi<float>(), handedness::right, tuning);
    CHECK(near(away.uphill, -grade, tolerance));
    // Aimed across the slope, a right-hander stands on the ball's left.
    const stance_slope across_right = stance_at(area, ball, glm::radians(90.0f), handedness::right, tuning);  // feet down the slope
    CHECK(near(across_right.ball_above_feet, grade, tolerance));
    CHECK(near(across_right.uphill, 0.0f, tolerance));
    const stance_slope across_left = stance_at(area, ball, glm::radians(-90.0f), handedness::right, tuning);
    CHECK(near(across_left.ball_above_feet, -grade, tolerance));
}

TEST_CASE("a bunker's lip does not tilt a stance more than the lip itself, and its floor reads level") {
    const game_tuning& tuning = shipped_content().tuning;
    const terrain_zone_tuning& zones = tuning.terrain.zones;
    const float radius = 7.0f;
    const glm::vec3 centre(0.0f, 0.0f, 150.0f);
    hole_data hole = straight_hole(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, 300.0f), 60.0f);
    hole.material_zones = {circle_zone(material_zone_type::bunker, centre, radius)};
    const play_area area = hole_area(hole, tuning);
    // Steepest slope of a smoothstep lip: 1.5 * depth / lip width.
    const float lip_steepest = std::atan(1.5f * zones.bunker_depth / zones.bunker_lip_meters);
    // Digging in lowers the feet a little under the ball, which reads as a small ball above the feet.
    const float dig_slope = std::atan(tuning.lies.bunker_feet_dig_meters / tuning.lies.stance_ball_distance_meters);
    const float tolerance = glm::radians(1.0f);
    // The ball `inside` metres from the bunker's edge at +x. Aimed along +z a right-hander's feet stand
    // 0.7 m to +x (the edge side); aimed along -z, to -x (the centre side); a left-hander's are opposite.
    const auto ball_at = [&](const float inside) { return centre + glm::vec3(radius - inside, 0.0f, 0.0f); };
    const auto stance = [&](const float inside, const float aim_degrees, const handedness hand) {
        return stance_at(area, ball_at(inside), glm::radians(aim_degrees), hand, tuning);
    };
    // Far enough in that the feet, 0.7 m out and a foot's length wide, stand on the floor for any aim.
    for (const handedness hand : {handedness::right, handedness::left}) {
        for (const float aim_degrees : {0.0f, 90.0f, 180.0f, -90.0f}) {
            const stance_slope slope = stance(3.0f, aim_degrees, hand);
            CHECK(near(slope.ball_above_feet, dig_slope, tolerance));
            CHECK(near(slope.uphill, 0.0f, tolerance));
        }
    }
    // 2 m in, the lip's foot is 0.5 m from the ball: feet to the sides, or on the centre side, stand on the floor.
    for (const handedness hand : {handedness::right, handedness::left}) {
        const float edge_side = hand == handedness::right ? 0.0f : 180.0f;
        for (const float aim_degrees : {90.0f, -90.0f, edge_side + 180.0f}) {
            const stance_slope slope = stance(2.0f, aim_degrees, hand);
            CHECK(near(slope.ball_above_feet, dig_slope, tolerance));
            CHECK(near(slope.uphill, 0.0f, tolerance));
        }
        // Feet on the edge side stand on the lip, higher than the ball.
        const stance_slope on_lip = stance(2.0f, edge_side, hand);
        CHECK(on_lip.ball_above_feet < -glm::radians(2.0f));
        CHECK(on_lip.ball_above_feet >= -lip_steepest);
    }
    for (const handedness hand : {handedness::right, handedness::left}) {
        for (const float aim_degrees : {0.0f, 90.0f, 180.0f, -90.0f}) {
            const stance_slope slope = stance(1.0f, aim_degrees, hand);
            CHECK(std::abs(slope.ball_above_feet) <= lip_steepest);
            CHECK(std::abs(slope.uphill) <= lip_steepest);
        }
    }
}

TEST_CASE("a driver off the ground is struck low and spins more than off a tee, while an iron meets the ball alike") {
    const ball_on_lie teed{ball_lie::tee, {}, 0.0f};
    const ball_on_lie deck{ball_lie::fairway, {}, 0.0f};
    const game_tuning& tuning = shipped_content().tuning;
    const club_definition& driver = club_labelled("DR");
    const strike_outcome off_tee = club_strike(driver, stock_swing(driver, tuning, 1.0f, (teed).lie, 0.0f), teed, tuning);
    const strike_outcome off_deck = club_strike(driver, stock_swing(driver, tuning, 1.0f, (deck).lie, 0.0f), deck, tuning);
    CHECK(off_deck.launch.spin > off_tee.launch.spin * 1.1f);
    CHECK(off_deck.launch.ball_speed < off_tee.launch.ball_speed);
    CHECK(off_deck.centredness < off_tee.centredness);

    const launch_conditions iron_tee = struck_from("7I", teed);
    const launch_conditions iron_deck = struck_from("7I", deck);
    CHECK(iron_deck.ball_speed == iron_tee.ball_speed);
    CHECK(iron_deck.spin == iron_tee.spin);
}

TEST_CASE("a stock bunker shot starts at the aim for either hand, aiming the body left to open the face") {
    const game_tuning& tuning = shipped_content().tuning;
    const club_definition& wedge = club_labelled("SW");
    for (const handedness hand : {handedness::right, handedness::left}) {
        for (const float aim : {0.0f, 0.7f}) {
            const shot_setup setup = stock_setup(wedge, ball_lie::bunker, glm::vec3(0.0f), aim, hand, 0.0f, tuning.setup);
            CHECK(hand_sign(hand) * (setup.aim_angle - aim) > glm::radians(1.0f));
            const strike_outcome struck = club_strike(wedge, setup, ball_on_lie{ball_lie::bunker, {}, 0.0f, hand}, tuning);
            CHECK(std::abs(wrap_angle(struck.launch.direction - aim)) < glm::radians(2.0f));
        }
    }
}

TEST_CASE("only a bunker turns the stock path from the aim, and resetting a stock bunker setup leaves it as it was") {
    const game_tuning& tuning = shipped_content().tuning;
    const club_definition& wedge = club_labelled("SW");
    for (const ball_lie lie : {ball_lie::tee, ball_lie::fairway, ball_lie::rough, ball_lie::heavy_rough, ball_lie::green}) {
        CHECK(stock_setup(wedge, lie, glm::vec3(0.0f), 0.4f, handedness::right, 0.0f, tuning.setup).aim_angle == 0.4f);
    }
    for (const handedness hand : {handedness::right, handedness::left}) {
        const shot_setup stock = stock_setup(wedge, ball_lie::bunker, glm::vec3(0.0f), 0.4f, hand, 0.02f, tuning.setup);
        const float aim = stock.aim_angle - stock_path_offset(wedge, ball_lie::bunker, hand, 0.02f, tuning.setup);
        const shot_setup reset = stock_setup(wedge, ball_lie::bunker, glm::vec3(0.0f), aim, hand, 0.02f, tuning.setup);
        CHECK(near(reset.aim_angle, stock.aim_angle, 1e-6f));
        CHECK(near(aim, 0.4f, 1e-6f));
    }
}
