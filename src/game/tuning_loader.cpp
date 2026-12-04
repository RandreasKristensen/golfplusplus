#include "game/tuning_loader.h"

#include "game/json_util.h"
#include "game/sky_clock.h"

#include <cstddef>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
// Reads fields of one section and records the ones that are missing.
struct section_reader {
    const json* section = nullptr;
    std::string name;
    std::vector<std::string>* missing = nullptr;

    float number(const char* key) const {
        const std::optional<float> value = section != nullptr ? json_float(*section, key) : std::nullopt;
        if (!value) {
            missing->push_back(name + "." + key);
        }
        return value.value_or(0.0f);
    }

    int integer(const char* key) const {
        const std::optional<int> value = section != nullptr ? json_int(*section, key) : std::nullopt;
        if (!value) {
            missing->push_back(name + "." + key);
        }
        return value.value_or(0);
    }

    // Days since 1970-01-01 of a "YYYY-MM-DD" date.
    std::int64_t date(const char* key) const {
        const std::optional<std::string> text = section != nullptr ? json_string(*section, key) : std::nullopt;
        const std::optional<std::int64_t> days = text ? parse_civil_date(*text) : std::nullopt;
        if (!days) {
            missing->push_back(name + "." + key);
        }
        return days.value_or(0);
    }

    // [[x, y], ...] with rising x.
    tuning_curve curve(const char* key) const {
        tuning_curve out;
        const json* points = section != nullptr ? json_array(*section, key) : nullptr;
        bool valid = points != nullptr && !points->empty();
        for (std::size_t i = 0; valid && i < points->size(); ++i) {
            const std::optional<glm::vec2> point = json_vec2((*points)[i]);
            valid = point && (out.points.empty() || point->x > out.points.back().x);
            if (valid) {
                out.points.push_back(*point);
            }
        }
        if (!valid) {
            missing->push_back(name + "." + key);
        }
        return out;
    }

    // [[height, scale], ...] with rising heights.
    wind_profile profile(const char* key) const {
        wind_profile out;
        const json* points = section != nullptr ? json_array(*section, key) : nullptr;
        bool valid = points != nullptr && !points->empty();
        for (std::size_t i = 0; valid && i < points->size(); ++i) {
            const std::optional<glm::vec2> point = json_vec2((*points)[i]);
            valid = point && (out.points.empty() || point->x > out.points.back().height);
            if (valid) {
                out.points.push_back(wind_profile_point{point->x, point->y});
            }
        }
        if (!valid) {
            missing->push_back(name + "." + key);
        }
        return out;
    }

    glm::vec3 vec3(const char* key) const {
        const std::optional<glm::vec3> value = section != nullptr ? json_vec3(*section, key) : std::nullopt;
        if (!value) {
            missing->push_back(name + "." + key);
        }
        return value.value_or(glm::vec3(0.0f));
    }

    // A non-empty list of [r, g, b].
    std::vector<glm::vec3> vec3_list(const char* key) const {
        const json* values = section != nullptr ? json_array(*section, key) : nullptr;
        const std::optional<std::vector<glm::vec3>> list = values != nullptr ? json_vec3_array(*values) : std::nullopt;
        if (!list || list->empty()) {
            missing->push_back(name + "." + key);
        }
        return list.value_or(std::vector<glm::vec3>{});
    }
};
}

namespace {
game_tuning_parse_result parse_game_tuning(const json& root) {
    game_tuning_parse_result result;
    std::vector<std::string> missing;
    const auto section = [&](const char* name) {
        return section_reader{json_object(root, name), name, &missing};
    };

    game_tuning tuning;
    const section_reader dap = section("dap");
    tuning.dap.reach_meters = dap.number("reach_meters");
    if (tuning.dap.reach_meters <= 0.0f) { missing.push_back("dap.reach_meters"); }
    tuning.dap.seconds = dap.number("seconds");
    if (tuning.dap.seconds <= 0.0f) { missing.push_back("dap.seconds"); }
    tuning.dap.offer_seconds = dap.number("offer_seconds");
    if (tuning.dap.offer_seconds <= 0.0f) { missing.push_back("dap.offer_seconds"); }
    for (const auto& [name, value] : {std::pair<const char*, float*>{"windup_share", &tuning.dap.windup_share},
             {"contact_share", &tuning.dap.contact_share}, {"clasp_share", &tuning.dap.clasp_share},
             {"release_share", &tuning.dap.release_share}, {"hand_height_meters", &tuning.dap.hand_height_meters},
             {"windup_out_meters", &tuning.dap.windup_out_meters},
             {"windup_back_meters", &tuning.dap.windup_back_meters},
             {"windup_drop_meters", &tuning.dap.windup_drop_meters},
             {"elbow_bend_share", &tuning.dap.elbow_bend_share}, {"palm_width_meters", &tuning.dap.palm_width_meters},
             {"palm_length_meters", &tuning.dap.palm_length_meters},
             {"palm_thickness_meters", &tuning.dap.palm_thickness_meters},
             {"finger_width_meters", &tuning.dap.finger_width_meters},
             {"finger_thickness_meters", &tuning.dap.finger_thickness_meters},
             {"finger_base_meters", &tuning.dap.finger_base_meters},
             {"finger_middle_meters", &tuning.dap.finger_middle_meters},
             {"finger_tip_meters", &tuning.dap.finger_tip_meters},
             {"thumb_thickness_meters", &tuning.dap.thumb_thickness_meters},
             {"thumb_base_meters", &tuning.dap.thumb_base_meters},
             {"thumb_middle_meters", &tuning.dap.thumb_middle_meters},
             {"thumb_tip_meters", &tuning.dap.thumb_tip_meters}, {"grip_curl_degrees", &tuning.dap.grip_curl_degrees}}) {
        *value = dap.number(name);
        if (*value <= 0.0f) { missing.push_back(std::string("dap.") + name); }
    }
    if (tuning.dap.windup_share >= tuning.dap.contact_share || tuning.dap.contact_share >= tuning.dap.clasp_share ||
        tuning.dap.clasp_share >= tuning.dap.release_share ||
        tuning.dap.release_share >= 1.0f) { missing.push_back("dap.timeline"); }
    const section_reader scale = section("scale");
    tuning.scale.meters_per_world_unit = scale.number("meters_per_world_unit");
    tuning.scale.ball_physics_radius_meters = scale.number("ball_physics_radius_meters");
    tuning.scale.ball_visual_radius_meters = scale.number("ball_visual_radius_meters");
    tuning.scale.pin_visual_height_meters = scale.number("pin_visual_height_meters");
    tuning.scale.practice_pin_visual_height_meters = scale.number("practice_pin_visual_height_meters");
    tuning.scale.flagstick_radius_meters = scale.number("flagstick_radius_meters");

    const section_reader terrain = section("terrain");
    tuning.terrain.min_sections = terrain.integer("min_sections");
    tuning.terrain.ground_cell_size = terrain.number("ground_cell_size");
    tuning.terrain.ground_blend_distance = terrain.number("ground_blend_distance");
    tuning.terrain.zones.bunker_depth = terrain.number("bunker_depth");
    tuning.terrain.zones.bunker_lip_meters = terrain.number("bunker_lip_meters");
    tuning.terrain.zones.water_bank_meters = terrain.number("water_bank_meters");
    tuning.terrain.zones.water_shore_meters = terrain.number("water_shore_meters");
    tuning.terrain.zones.water_edge_slope = terrain.number("water_edge_slope");
    tuning.terrain.zones.water_min_depth = terrain.number("water_min_depth");
    tuning.terrain.zones.water_max_depth = terrain.number("water_max_depth");
    tuning.terrain.fairway_cell_size = terrain.number("fairway_cell_size");
    tuning.terrain.zone_cell_size = terrain.number("zone_cell_size");
    tuning.terrain.relief.scale = terrain.number("relief_scale");
    tuning.terrain.relief.shape_meters = terrain.number("relief_shape_meters");
    tuning.terrain.relief.green_scale = terrain.number("green_relief_scale");
    tuning.terrain.relief.green_blend_distance = terrain.number("green_relief_blend_distance");

    const section_reader physics = section("physics");
    tuning.physics.water_drag_coeff = physics.number("water_drag_coeff");
    tuning.physics.water_spin_decay = physics.number("water_spin_decay");

    const section_reader flight = section("flight");
    tuning.physics.aero.mass = flight.number("mass_kg");
    tuning.physics.aero.lift_max = flight.number("lift_max");
    tuning.physics.aero.lift_half_spin = flight.number("lift_half_spin");
    tuning.physics.aero.lift_crisis = flight.number("lift_crisis");
    tuning.physics.aero.drag_base = flight.number("drag_base");
    tuning.physics.aero.drag_spin = flight.number("drag_spin");
    tuning.physics.aero.drag_crisis = flight.number("drag_crisis");
    tuning.physics.aero.crisis_re_start = flight.number("crisis_re_start");
    tuning.physics.aero.crisis_re_end = flight.number("crisis_re_end");
    tuning.physics.aero.spin_decay = flight.number("spin_decay");

    const section_reader air = section("air");
    tuning.physics.air.sea_level_pressure = air.number("sea_level_pressure_pa");
    tuning.physics.air.standard_temperature = air.number("standard_temperature_k");
    tuning.physics.air.lapse_rate = air.number("lapse_rate_k_per_m");
    tuning.physics.air.gas_constant = air.number("gas_constant");
    tuning.physics.air.viscosity = air.number("viscosity_pa_s");

    const section_reader wind = section("wind");
    tuning.wind.profile = wind.profile("height_profile");
    tuning.wind.hours = wind.number("hours");
    tuning.wind.calm_speed = wind.number("calm_speed");
    tuning.wind.max_speed = wind.number("max_speed");
    tuning.wind.storm_speed = wind.number("storm_speed");
    tuning.wind.direction_hours = wind.number("direction_hours");
    tuning.wind.direction_swing = wind.number("direction_swing");

    const section_reader weather = section("weather");
    tuning.weather.regime_hours = weather.number("regime_hours");
    tuning.weather.regime_weight = weather.number("regime_weight");
    tuning.weather.spell_hours = weather.number("spell_hours");
    tuning.weather.detail_hours = weather.number("detail_hours");
    tuning.weather.detail_weight = weather.number("detail_weight");
    tuning.weather.cloud_start = weather.number("cloud_start");
    tuning.weather.cloud_full = weather.number("cloud_full");
    tuning.weather.cloud_trend = weather.number("cloud_trend");
    tuning.weather.rain_start = weather.number("rain_start");
    tuning.weather.rain_full = weather.number("rain_full");
    tuning.weather.rain_lag_hours = weather.number("rain_lag_hours");
    tuning.weather.sun_shower_keep = weather.number("sun_shower_keep");
    tuning.weather.sun_shower_cloud = weather.number("sun_shower_cloud");
    tuning.weather.light_rain = weather.number("light_rain");
    tuning.weather.rain = weather.number("rain");
    tuning.weather.heavy_rain = weather.number("heavy_rain");
    tuning.weather.thunder_start = weather.number("thunder_start");
    tuning.weather.thunder_full = weather.number("thunder_full");
    tuning.weather.fog_hours = weather.number("fog_hours");
    tuning.weather.fog_regime_weight = weather.number("fog_regime_weight");
    tuning.weather.fog_start = weather.number("fog_start");
    tuning.weather.fog_full = weather.number("fog_full");
    tuning.weather.fog_rain_clear = weather.number("fog_rain_clear");
    tuning.weather.fog_calm_wind = weather.number("fog_calm_wind");
    tuning.weather.fog_wind_clear = weather.number("fog_wind_clear");
    tuning.weather.light_fog = weather.number("light_fog");
    tuning.weather.fog = weather.number("fog");
    tuning.weather.wetting_per_hour = weather.number("wetting_per_hour");
    tuning.weather.drying_per_hour = weather.number("drying_per_hour");
    tuning.weather.history_hours = weather.number("history_hours");
    tuning.weather.step_hours = weather.number("step_hours");

    const section_reader seasons = section("seasons");
    const auto months = [&](const char* key, std::array<float, 12>& out) {
        const json* values = seasons.section != nullptr ? json_array(*seasons.section, key) : nullptr;
        if (values == nullptr || values->size() != out.size()) {
            missing.push_back(std::string("seasons.") + key);
            return;
        }
        for (std::size_t i = 0; i < out.size(); ++i) {
            const json& value = (*values)[i];
            if (!value.is_number()) {
                missing.push_back(std::string("seasons.") + key);
                return;
            }
            out[i] = value.get<float>();
        }
    };
    months("storm_bias", tuning.weather.seasons.storm_bias);
    months("fog_bias", tuning.weather.seasons.fog_bias);
    months("wind_scale", tuning.weather.seasons.wind_scale);
    months("thunder_scale", tuning.weather.seasons.thunder_scale);

    const section_reader temperature = section("temperature");
    tuning.weather.temperature.coldest_hour = temperature.number("coldest_hour");
    tuning.weather.temperature.warmest_hour = temperature.number("warmest_hour");
    tuning.weather.temperature.cloud_range_damping = temperature.number("cloud_range_damping");
    tuning.weather.temperature.rain_cooling_c = temperature.number("rain_cooling_c");
    tuning.weather.temperature.noise_c = temperature.number("noise_c");
    tuning.weather.temperature.noise_hours = temperature.number("noise_hours");

    const section_reader ball = section("ball");
    tuning.ball.stop_speed = ball.number("stop_speed");
    tuning.ball.water_linger_seconds = ball.number("water_linger_seconds");
    tuning.ball.water_restitution = ball.number("water_restitution");
    tuning.ball.water_friction = ball.number("water_friction");
    tuning.ball.settle_speed = ball.number("settle_speed");

    const section_reader surfaces = section("surfaces");
    const auto surface = [&](const char* name, const bool own_stimp) {
        const section_reader of{surfaces.section != nullptr ? json_object(*surfaces.section, name) : nullptr,
                                std::string("surfaces.") + name, &missing};
        surface_tuning out;
        out.dry.contact_angle_scale = of.number("contact_angle_scale");
        out.dry.restitution_scale = of.number("restitution_scale");
        out.dry.friction = of.number("friction");
        out.dry.stimp_feet = own_stimp ? of.number("stimp_feet") : 0.0f;
        out.dry.grass_drag = of.number("grass_drag");
        out.dry.plug_speed = of.number("plug_speed");
        out.dry.plug_depth = of.number("plug_depth");
        out.wet_stimp_scale = of.number("wet_stimp_scale");
        out.wet_contact_angle_scale = of.number("wet_contact_angle_scale");
        out.wet_restitution_scale = of.number("wet_restitution_scale");
        out.wet_friction_scale = of.number("wet_friction_scale");
        out.wet_plug_speed_scale = of.number("wet_plug_speed_scale");
        return out;
    };
    tuning.surfaces.fairway = surface("fairway", true);
    tuning.surfaces.rough = surface("rough", true);
    tuning.surfaces.heavy_rough = surface("heavy_rough", true);
    tuning.surfaces.green = surface("green", false);
    tuning.surfaces.bunker = surface("bunker", true);
    const section_reader cart_surfaces{surfaces.section != nullptr ? json_object(*surfaces.section, "cart") : nullptr,
                                       "surfaces.cart", &missing};
    const auto cart_surface = [&](const char* name) {
        const section_reader of{cart_surfaces.section != nullptr ? json_object(*cart_surfaces.section, name) : nullptr,
                                std::string("surfaces.cart.") + name, &missing};
        return cart_surface_tuning{of.number("rolling_resistance"), of.number("grip"),
                                   of.number("wet_rolling_resistance_scale"), of.number("wet_grip_scale")};
    };
    tuning.surfaces.cart.path = cart_surface("path");
    tuning.surfaces.cart.fairway = cart_surface("fairway");
    tuning.surfaces.cart.rough = cart_surface("rough");
    tuning.surfaces.cart.heavy_rough = cart_surface("heavy_rough");
    tuning.surfaces.cart.green = cart_surface("green");
    tuning.surfaces.cart.bunker = cart_surface("bunker");
    tuning.surfaces.cart.water = cart_surface("water");

    const section_reader cup = section("cup");
    tuning.cup.radius_meters = cup.number("radius_meters");
    tuning.cup.depth_meters = cup.number("depth_meters");
    tuning.cup.leniency = cup.number("leniency");
    tuning.cup.rim_radius_meters = cup.number("rim_radius_meters");
    tuning.cup.contact.rim_restitution = cup.number("rim_restitution");
    tuning.cup.contact.rim_grip = cup.number("rim_grip");
    tuning.cup.contact.wall_grip = cup.number("wall_grip");
    tuning.cup.contact.liner_restitution = cup.number("liner_restitution");
    tuning.cup.contact.liner_friction = cup.number("liner_friction");
    tuning.cup.flagstick_radius_meters = cup.number("flagstick_radius_meters");
    tuning.cup.wrong_cup_drop_distance_meters = cup.number("wrong_cup_drop_distance_meters");

    const section_reader swing = section("swing");
    tuning.swing.backswing_seconds = swing.number("backswing_seconds");
    tuning.swing.downswing_seconds = swing.number("downswing_seconds");
    tuning.swing.putt_backswing_seconds = swing.number("putt_backswing_seconds");
    tuning.swing.putt_downswing_seconds = swing.number("putt_downswing_seconds");
    tuning.swing.meter_full_seconds = swing.number("meter_full_seconds");
    tuning.swing.timing_window_seconds = swing.number("timing_window_seconds");
    tuning.swing.timing_full_seconds = swing.number("timing_full_seconds");
    tuning.swing.speed_share = swing.curve("speed_share");
    tuning.swing.putting_speed_share = swing.curve("putting_speed_share");
    tuning.swing.ball_position_loft_degrees = swing.number("ball_position_loft_degrees");
    tuning.swing.ball_position_attack_degrees = swing.number("ball_position_attack_degrees");
    tuning.swing.pure_strike_centredness = swing.number("pure_strike_centredness");

    const section_reader setup = section("setup");
    tuning.setup.aim_step_degrees = setup.number("aim_step_degrees");
    tuning.setup.face_step_degrees = setup.number("face_step_degrees");
    tuning.setup.ball_position_step = setup.number("ball_position_step");
    tuning.setup.backswing_step_short = setup.number("backswing_step_short");
    tuning.setup.backswing_step_full = setup.number("backswing_step_full");
    tuning.setup.putter_backswing_step_short = setup.number("putter_backswing_step_short");
    tuning.setup.putter_backswing_step_full = setup.number("putter_backswing_step_full");
    tuning.setup.overswing_max = setup.number("overswing_max");
    tuning.setup.ball_position_meters = setup.number("ball_position_meters");
    tuning.setup.repeat_delay_seconds = setup.number("repeat_delay_seconds");
    tuning.setup.repeat_rate = setup.number("repeat_rate");
    tuning.setup.repeat_acceleration = setup.number("repeat_acceleration");
    tuning.setup.max_repeat_rate = setup.number("max_repeat_rate");
    tuning.setup.drag_threshold_counts = setup.integer("drag_threshold_counts");
    tuning.setup.pull_counts_per_step = setup.integer("pull_counts_per_step");
    tuning.setup.swipe_drag_counts = setup.integer("swipe_drag_counts");
    tuning.setup.swipe_wheel_amount = setup.number("swipe_wheel_amount");

    const section_reader player = section("player");
    tuning.player.walk_speed = player.number("walk_speed");
    tuning.player.run_factor = player.number("run_factor");
    tuning.player.turn_rate = player.number("turn_rate");
    tuning.player.look_pitch_rate = player.number("look_pitch_rate");
    tuning.player.max_look_pitch = player.number("max_look_pitch");
    tuning.player.mouse_look_radians = player.number("mouse_look_radians");
    tuning.player.ball_interact_radius = player.number("ball_interact_radius");
    tuning.player.ball_pickup_hold_seconds = player.number("ball_pickup_hold_seconds");
    tuning.player.flag_reach = player.number("flag_reach");
    tuning.player.bag_reach = player.number("bag_reach");
    tuning.player.bag_set_down_distance = player.number("bag_set_down_distance");
    tuning.player.bag_handle_seconds = player.number("bag_handle_seconds");
    tuning.player.club_swap_seconds = player.number("club_swap_seconds");
    tuning.player.ball_stand_off_distance = player.number("ball_stand_off_distance");
    tuning.player.jump_speed = player.number("jump_speed");
    tuning.player.jump_gravity = player.number("jump_gravity");
    tuning.player.body_radius = player.number("body_radius");
    tuning.player.step_up = player.number("step_up");

    const section_reader cart = section("cart");
    tuning.cart.steering_wheel_rate = cart.number("steering_wheel_rate");
    tuning.cart.time_scale = cart.number("time_scale");
    tuning.cart.seat_offset = cart.number("seat_offset");
    tuning.cart.bag_behind_seat = cart.number("bag_behind_seat");
    tuning.cart.board_reach = cart.number("board_reach");
    tuning.cart.door_depth = cart.number("door_depth");
    tuning.cart.door_half_length = cart.number("door_half_length");
    tuning.cart.door_push_share = cart.number("door_push_share");
    tuning.cart.door_push_seconds = cart.number("door_push_seconds");
    tuning.cart.scoot_seconds = cart.number("scoot_seconds");
    tuning.cart.fall_restitution = cart.number("fall_restitution");
    tuning.cart.step_out_distance = cart.number("step_out_distance");
    tuning.cart.step_seconds = cart.number("step_seconds");
    tuning.cart.park_ahead_distance = cart.number("park_ahead_distance");
    tuning.cart.park_side_distance = cart.number("park_side_distance");
    tuning.cart.park_spacing = cart.number("park_spacing");
    tuning.cart.road_reach_margin = cart.number("road_reach_margin");
    tuning.cart.min_road_reach = cart.number("min_road_reach");
    tuning.cart.body_half_width = cart.number("body_half_width");
    tuning.cart.body_front = cart.number("body_front");
    tuning.cart.body_back = cart.number("body_back");
    tuning.cart.step_up = cart.number("step_up");
    tuning.cart.crash_sound_speed = cart.number("crash_sound_speed");
    tuning.cart.scrape_friction = cart.number("scrape_friction");
    tuning.cart.motor_idle_pitch = cart.number("motor_idle_pitch");
    tuning.cart.motor_top_speed_pitch = cart.number("motor_top_speed_pitch");
    tuning.cart.motor_load_pitch = cart.number("motor_load_pitch");

    const section_reader camera = section("camera");
    tuning.camera.walking_eye_height = camera.number("walking_eye_height");
    tuning.camera.walking_look_distance = camera.number("walking_look_distance");
    tuning.camera.address_eye_height = camera.number("address_eye_height");
    tuning.camera.address_eye_out = camera.number("address_eye_out");
    tuning.camera.address_target_yaw_degrees = camera.number("address_target_yaw_degrees");
    tuning.camera.address_target_pitch_degrees = camera.number("address_target_pitch_degrees");
    tuning.camera.address_down_yaw_degrees = camera.number("address_down_yaw_degrees");
    tuning.camera.address_down_pitch_degrees = camera.number("address_down_pitch_degrees");
    tuning.camera.address_min_yaw_degrees = camera.number("address_min_yaw_degrees");
    tuning.camera.address_max_yaw_degrees = camera.number("address_max_yaw_degrees");
    tuning.camera.address_min_pitch_degrees = camera.number("address_min_pitch_degrees");
    tuning.camera.address_max_pitch_degrees = camera.number("address_max_pitch_degrees");
    tuning.camera.address_snap_seconds = camera.number("address_snap_seconds");
    tuning.camera.follow_side_distance = camera.number("follow_side_distance");
    tuning.camera.follow_back_distance = camera.number("follow_back_distance");
    tuning.camera.follow_eye_height = camera.number("follow_eye_height");
    tuning.camera.follow_look_height = camera.number("follow_look_height");
    tuning.camera.follow_roll_meters = camera.number("follow_roll_meters");
    tuning.camera.transition_seconds = camera.number("transition_seconds");
    tuning.camera.transition_jump_distance = camera.number("transition_jump_distance");
    tuning.camera.viewmodel_fov_degrees = camera.number("viewmodel_fov_degrees");

    const section_reader rangefinder = section("rangefinder");
    tuning.rangefinder.magnification = rangefinder.number("magnification");
    tuning.rangefinder.raise_seconds = rangefinder.number("raise_seconds");
    tuning.rangefinder.min_range_meters = rangefinder.number("min_range_meters");
    tuning.rangefinder.flag_range_meters = rangefinder.number("flag_range_meters");
    tuning.rangefinder.max_range_meters = rangefinder.number("max_range_meters");
    tuning.rangefinder.march_step_meters = rangefinder.number("march_step_meters");
    tuning.rangefinder.refine_steps = rangefinder.integer("refine_steps");
    tuning.rangefinder.flag_lock_degrees = rangefinder.number("flag_lock_degrees");
    tuning.rangefinder.jolt_seconds = rangefinder.number("jolt_seconds");
    tuning.rangefinder.jolt_flashes = rangefinder.integer("jolt_flashes");
    tuning.rangefinder.surround_brightness = rangefinder.number("surround_brightness");
    tuning.rangefinder.surround_saturation = rangefinder.number("surround_saturation");
    tuning.rangefinder.person_height = rangefinder.number("person_height");
    tuning.rangefinder.cart_height = rangefinder.number("cart_height");
    tuning.rangefinder.ping_seconds = rangefinder.number("ping_seconds");
    tuning.rangefinder.fog_reach_meters = rangefinder.number("fog_reach_meters");
    tuning.rangefinder.rain_reach_meters = rangefinder.number("rain_reach_meters");
    tuning.rangefinder.fog_false_share = rangefinder.number("fog_false_share");
    tuning.rangefinder.rain_false_share = rangefinder.number("rain_false_share");
    tuning.rangefinder.false_return_meters = rangefinder.number("false_return_meters");

    const section_reader pacing = section("pacing");
    tuning.pacing.walk_factor = pacing.number("walk_factor");
    if (!std::isfinite(tuning.pacing.walk_factor) || tuning.pacing.walk_factor <= 0.0f || tuning.pacing.walk_factor >= 1.0f) {
        missing.push_back("pacing.walk_factor");
    }
    tuning.pacing.pace_meters = pacing.number("pace_meters");
    tuning.pacing.popup_ahead_meters = pacing.number("popup_ahead_meters");
    tuning.pacing.popup_drop_meters = pacing.number("popup_drop_meters");

    const section_reader green_read = section("green_read");
    tuning.green_read.walk_factor = green_read.number("walk_factor");
    if (!std::isfinite(tuning.green_read.walk_factor) || tuning.green_read.walk_factor <= 0.0f || tuning.green_read.walk_factor >= 1.0f) {
        missing.push_back("green_read.walk_factor");
    }
    tuning.green_read.eye_height = green_read.number("eye_height");
    tuning.green_read.crouch_seconds = green_read.number("crouch_seconds");
    tuning.green_read.spacing_meters = green_read.number("spacing_meters");
    tuning.green_read.radius_meters = green_read.number("radius_meters");
    tuning.green_read.edge_fade_meters = green_read.number("edge_fade_meters");
    tuning.green_read.clear_meters = green_read.number("clear_meters");
    tuning.green_read.drift_meters = green_read.number("drift_meters");
    tuning.green_read.drift_speed_per_percent = green_read.number("drift_speed_per_percent");
    tuning.green_read.level_percent = green_read.number("level_percent");

    const section_reader shot_preview = section("shot_preview");
    tuning.shot_preview.step_seconds = shot_preview.number("step_seconds");
    tuning.shot_preview.start_line_share = shot_preview.number("start_line_share");
    tuning.shot_preview.start_line_min_meters = shot_preview.number("start_line_min_meters");
    tuning.shot_preview.putt_line_meters = shot_preview.number("putt_line_meters");
    tuning.shot_preview.putt_line_step_meters = shot_preview.number("putt_line_step_meters");

    const section_reader flight_path = section("flight_path");
    tuning.flight_path.colors = flight_path.vec3_list("colors");
    tuning.flight_path.alpha = flight_path.number("alpha");
    tuning.flight_path.min_point_spacing = flight_path.number("min_point_spacing");
    tuning.flight_path.max_points = flight_path.integer("max_points");
    tuning.flight_path.width_share = flight_path.number("width_share");
    tuning.flight_path.fade_seconds = flight_path.number("fade_seconds");

    const section_reader xp_drops = section("xp_drops");
    tuning.xp_drops.lifetime_seconds = xp_drops.number("lifetime_seconds");
    tuning.xp_drops.min_visible_xp = xp_drops.integer("min_visible_xp");

    const section_reader shot_numbers = section("shot_numbers");
    tuning.shot_numbers.crit_share = shot_numbers.number("crit_share");
    tuning.shot_numbers.lifetime_seconds = shot_numbers.number("lifetime_seconds");
    tuning.shot_numbers.fall = shot_numbers.number("fall");
    tuning.shot_numbers.fade_share = shot_numbers.number("fade_share");
    tuning.shot_numbers.half_height = shot_numbers.number("half_height");
    tuning.shot_numbers.long_half_height = shot_numbers.number("long_half_height");
    tuning.shot_numbers.long_meters = shot_numbers.number("long_meters");
    tuning.shot_numbers.crit_size = shot_numbers.number("crit_size");
    tuning.shot_numbers.start_size = shot_numbers.number("start_size");
    tuning.shot_numbers.end_size = shot_numbers.number("end_size");

    const section_reader net = section("net");
    tuning.net.cart_reconcile_distance = net.number("cart_reconcile_distance");
    tuning.net.cart_reconcile_yaw = net.number("cart_reconcile_yaw");
    tuning.net.max_unacked_seconds = net.number("max_unacked_seconds");
    tuning.net.motion_heartbeat_seconds = net.number("motion_heartbeat_seconds");
    tuning.net.motion_min_interval_seconds = net.number("motion_min_interval_seconds");
    tuning.net.motion_correction_distance = net.number("motion_correction_distance");
    tuning.net.motion_correction_yaw = net.number("motion_correction_yaw");
    tuning.net.contact_send_meters = net.number("contact_send_meters");
    tuning.net.contact_send_interval_seconds = net.number("contact_send_interval_seconds");
    tuning.net.contact_prediction_hold_seconds = net.number("contact_prediction_hold_seconds");
    tuning.net.remote_extrapolation_seconds = net.number("remote_extrapolation_seconds");
    tuning.net.remote_correction_seconds = net.number("remote_correction_seconds");
    tuning.net.shot_correction_distance = net.number("shot_correction_distance");
    tuning.net.shot_correction_seconds = net.number("shot_correction_seconds");
    tuning.net.notice_seconds = net.number("notice_seconds");
    tuning.net.tee_book_refresh_seconds = net.number("tee_book_refresh_seconds");
    tuning.net.tee_book_list_timeout_seconds = net.number("tee_book_list_timeout_seconds");
    for (const auto& [name, value] : {std::pair<const char*, float>{"net.tee_book_refresh_seconds (positive)", tuning.net.tee_book_refresh_seconds},
                                      {"net.tee_book_list_timeout_seconds (positive)", tuning.net.tee_book_list_timeout_seconds}}) {
        if (!(value > 0.0f) || !std::isfinite(value)) { missing.push_back(name); }
    }
    tuning.net.ride_motion_interval_seconds = net.number("ride_motion_interval_seconds");
    tuning.net.ride_correction_seconds = net.number("ride_correction_seconds");

    const section_reader server = section("server");
    tuning.server.motion_cell_meters = server.number("motion_cell_meters");
    if (!(tuning.server.motion_cell_meters > 0.0f) || !std::isfinite(tuning.server.motion_cell_meters)) {
        missing.push_back("server.motion_cell_meters (positive)");
    }
    tuning.server.group_capacity = server.integer("group_capacity");
    tuning.server.group_tee_spacing_meters = server.number("group_tee_spacing_meters");
    tuning.server.tee_book_days_ahead = server.integer("tee_book_days_ahead");
    tuning.server.warmup_distance_meters = server.number("warmup_distance_meters");
    tuning.server.warmup_reach_meters = server.number("warmup_reach_meters");
    tuning.server.bus_reach_meters = server.number("bus_reach_meters");
    tuning.server.bus_early_minutes = server.integer("bus_early_minutes");
    tuning.server.last_call_seconds = server.number("last_call_seconds");
    tuning.server.departure_board_rows = server.integer("departure_board_rows");
    tuning.server.tee_expiry_minutes = server.integer("tee_expiry_minutes");
    tuning.server.tee_interval_minutes = server.integer("tee_interval_minutes");
    if (tuning.server.group_capacity <= 0 || tuning.server.tee_interval_minutes <= 0 ||
        tuning.server.tee_expiry_minutes <= 0 || tuning.server.tee_book_days_ahead < 0 ||
        tuning.server.bus_early_minutes < 0 || !(tuning.server.last_call_seconds > 0.0f) ||
        tuning.server.last_call_seconds > static_cast<float>(tuning.server.bus_early_minutes) * 60.0f || tuning.server.departure_board_rows <= 0 || !(tuning.server.bus_reach_meters > 0) || !(tuning.server.warmup_distance_meters > 0.0f) ||
        !(tuning.server.warmup_reach_meters > 0.0f) || !(tuning.server.group_tee_spacing_meters > 0.0f)) {
        missing.push_back("server tee times (positive interval, expiry, capacity and spacing; nonnegative bus lead; a last call within it; board rows)");
    }
    tuning.server.name_min_length = server.integer("name_min_length");
    tuning.server.name_max_length = server.integer("name_max_length");
    tuning.server.link_code_minutes = server.number("link_code_minutes");
    tuning.server.link_codes_per_hour = server.integer("link_codes_per_hour");
    tuning.server.link_failures_per_hour = server.integer("link_failures_per_hour");
    tuning.server.motion_speed_scale = server.number("motion_speed_scale");
    tuning.server.motion_distance_slack = server.number("motion_distance_slack");
    tuning.server.max_motion_gap_seconds = server.number("max_motion_gap_seconds");
    tuning.server.interact_slack = server.number("interact_slack");
    tuning.server.shot_time_slack_seconds = server.number("shot_time_slack_seconds");
    tuning.server.timing_slack_seconds = server.number("timing_slack_seconds");
    tuning.server.contact_rewind_seconds = server.number("contact_rewind_seconds");
    if (!(tuning.server.contact_rewind_seconds > 0.0f)) {
        missing.push_back("server.contact_rewind_seconds (positive)");
    }
    tuning.server.step_start_tolerance = server.number("step_start_tolerance");
    tuning.server.walk_xp_meters_per_hour = server.number("walk_xp_meters_per_hour");
    tuning.server.cart_xp_meters_per_hour = server.number("cart_xp_meters_per_hour");
    tuning.server.distance_count_meters = server.number("distance_count_meters");
    tuning.server.history_page_rounds = server.integer("history_page_rounds");
    const section_reader keeps{server.section != nullptr ? json_object(*server.section, "xp_award_keep_hours") : nullptr,
                               "server.xp_award_keep_hours", &missing};
    xp_award_keeps& award_keeps = tuning.server.xp_award_keep_hours;
    award_keeps.shot = keeps.number("shot");
    award_keeps.movement = keeps.number("movement");
    award_keeps.item = keeps.number("item");
    award_keeps.collectible = keeps.number("collectible");
    award_keeps.dap = keeps.number("dap");
    tuning.server.xp_rollup_interval_hours = server.number("xp_rollup_interval_hours");
    tuning.server.xp_rollup_batch_awards = server.integer("xp_rollup_batch_awards");
    if (!(award_keeps.shortest() > 0.0f) || !(tuning.server.xp_rollup_interval_hours > 0.0f) ||
        tuning.server.xp_rollup_interval_hours > award_keeps.shortest() || tuning.server.xp_rollup_batch_awards <= 0) {
        missing.push_back("server XP rollup (positive keeps and batch; a positive interval within the shortest keep)");
    }

    const section_reader hole_sign = section("hole_sign");
    tuning.hole_sign.edge_inset = hole_sign.number("edge_inset");
    tuning.hole_sign.forward_offset = hole_sign.number("forward_offset");
    tuning.hole_sign.look_ahead = hole_sign.number("look_ahead");
    tuning.hole_sign.board_width = hole_sign.number("board_width");
    tuning.hole_sign.board_height = hole_sign.number("board_height");
    tuning.hole_sign.board_thickness = hole_sign.number("board_thickness");
    tuning.hole_sign.board_lift = hole_sign.number("board_lift");
    tuning.hole_sign.post_radius = hole_sign.number("post_radius");

    const section_reader way_sign = section("way_sign");
    tuning.way_sign.path_reach = way_sign.number("path_reach");
    tuning.way_sign.green_offset = way_sign.number("green_offset");
    tuning.way_sign.behind_reach = way_sign.number("behind_reach");
    tuning.way_sign.behind_spread = way_sign.number("behind_spread");
    tuning.way_sign.tee_clearance = way_sign.number("tee_clearance");
    tuning.way_sign.path_offset = way_sign.number("path_offset");
    tuning.way_sign.board_length = way_sign.number("board_length");
    tuning.way_sign.digit_length = way_sign.number("digit_length");
    tuning.way_sign.space_length = way_sign.number("space_length");
    tuning.way_sign.board_height = way_sign.number("board_height");
    tuning.way_sign.board_thickness = way_sign.number("board_thickness");
    tuning.way_sign.board_gap = way_sign.number("board_gap");
    tuning.way_sign.board_lift = way_sign.number("board_lift");
    tuning.way_sign.post_radius = way_sign.number("post_radius");

    const section_reader cart_path = section("cart_path");
    tuning.cart_path.piece_length = cart_path.number("piece_length");
    tuning.cart_path.top_lift = cart_path.number("top_lift");
    tuning.cart_path.ball_stimp_feet = cart_path.number("ball_stimp_feet");
    tuning.cart_path.clearance = cart_path.number("clearance");
    if (!(tuning.cart_path.piece_length > 0.0f)) {
        missing.push_back("cart_path.piece_length (positive)");
    }

    const section_reader tee_box = section("tee_box");
    tuning.tee_box.width = tee_box.number("width");
    tuning.tee_box.length = tee_box.number("length");
    tuning.tee_box.sample_spacing = tee_box.number("sample_spacing");
    tuning.tee_box.blend_distance = tee_box.number("blend_distance");

    const section_reader fence = section("fence");
    tuning.fence.pole_radius = fence.number("pole_radius");

    const section_reader solids = section("solids");
    const auto contact = [&](const char* kind) {
        const section_reader of_kind{solids.section != nullptr ? json_object(*solids.section, kind) : nullptr,
                                     std::string("solids.") + kind, &missing};
        return solid_contact_tuning{of_kind.number("restitution"), of_kind.number("friction")};
    };
    tuning.solids.trunk = contact("trunk");
    tuning.solids.leaves = contact("leaves");
    tuning.solids.pole = contact("pole");
    tuning.solids.net = contact("net");
    tuning.solids.board = contact("board");
    tuning.solids.flagstick = contact("flagstick");
    tuning.solids.lamp = contact("lamp");
    tuning.solids.path = contact("path");
    tuning.solids.cart = contact("cart");
    tuning.solids.person = contact("person");
    tuning.solids.ball = contact("ball");
    tuning.solids.self_hit_grace_seconds = solids.number("self_hit_grace_seconds");
    tuning.solids.leaves_drag_per_meter = solids.number("leaves_drag_per_meter");
    tuning.solids.leaves_scatter_degrees_per_meter = solids.number("leaves_scatter_degrees_per_meter");
    tuning.solids.bush_density = solids.number("bush_density");

    const section_reader trees = section("trees");
    tuning.trees.bare_crown_density = trees.number("bare_crown_density");
    tuning.trees.withered_left_at_leaf_out = trees.number("withered_left_at_leaf_out");
    tuning.trees.summer_leaf_fall_per_day = trees.number("summer_leaf_fall_per_day");
    const json* species = trees.section != nullptr ? json_array(*trees.section, "species") : nullptr;
    for (std::size_t i = 0; species != nullptr && i < species->size(); ++i) {
        const json& entry = (*species)[i];
        const section_reader of{&entry, "trees.species[" + std::to_string(i) + "]", &missing};
        tree_species kind;
        kind.name = json_string(entry, "name").value_or("");
        kind.evergreen = json_bool(entry, "evergreen").value_or(false);
        kind.leaf_out_day = of.number("leaf_out_day");
        kind.full_leaf_day = of.number("full_leaf_day");
        kind.turned_day = of.number("turned_day");
        kind.bare_day = of.number("bare_day");
        kind.withered_share = of.number("withered_share");
        if (kind.name.empty() || species_index(tuning.trees, kind.name)) {
            missing.push_back("trees.species[" + std::to_string(i) + "].name");
        }
        tuning.trees.species.push_back(kind);
    }
    const json* year_seasons = trees.section != nullptr ? json_array(*trees.section, "seasons") : nullptr;
    for (std::size_t i = 0; year_seasons != nullptr && i < year_seasons->size(); ++i) {
        const json& entry = (*year_seasons)[i];
        const section_reader of{&entry, "trees.seasons[" + std::to_string(i) + "]", &missing};
        year_season season;
        season.name = json_string(entry, "name").value_or("");
        season.start_day = of.integer("start_day");
        const bool ordered = tuning.trees.seasons.empty() || season.start_day > tuning.trees.seasons.back().start_day;
        if (season.name.empty() || season.start_day < 1 || season.start_day > 365 || !ordered) {
            missing.push_back("trees.seasons[" + std::to_string(i) + "] (a name and a start day 1..365, later than the one before)");
        }
        tuning.trees.seasons.push_back(season);
    }
    if (year_seasons == nullptr || year_seasons->empty()) { missing.push_back("trees.seasons"); }
    const std::optional<std::string> default_species =
        trees.section != nullptr ? json_string(*trees.section, "default_species") : std::nullopt;
    if (species == nullptr || species->empty() || !default_species || !species_index(tuning.trees, *default_species)) {
        missing.push_back("trees.species");
    } else {
        // The default first: a tree whose hole file names no species is species 0.
        const std::uint8_t first = *species_index(tuning.trees, *default_species);
        std::swap(tuning.trees.species[0], tuning.trees.species[first]);
    }

    const section_reader floodlights = section("floodlights");
    tuning.floodlights.spacing = floodlights.number("spacing");
    tuning.floodlights.tee_clearance = floodlights.number("tee_clearance");
    tuning.floodlights.green_clearance = floodlights.number("green_clearance");
    tuning.floodlights.fairway_offset = floodlights.number("fairway_offset");
    tuning.floodlights.tee_offset = floodlights.number("tee_offset");
    tuning.floodlights.green_offset = floodlights.number("green_offset");
    tuning.floodlights.pole_height = floodlights.number("pole_height");
    tuning.floodlights.pole_radius = floodlights.number("pole_radius");
    tuning.floodlights.arm_length = floodlights.number("arm_length");
    tuning.floodlights.head_width = floodlights.number("head_width");
    tuning.floodlights.head_height = floodlights.number("head_height");
    tuning.floodlights.head_depth = floodlights.number("head_depth");
    tuning.floodlights.obstacle_clearance = floodlights.number("obstacle_clearance");
    tuning.floodlights.play_line_half_width = floodlights.number("play_line_half_width");
    tuning.floodlights.nudge_step = floodlights.number("nudge_step");
    tuning.floodlights.nudge_tries = floodlights.integer("nudge_tries");

    const section_reader sky_clock = section("sky_clock");
    tuning.sky_clock.anchor_unix_ms =
        sky_clock.date("anchor_real_date") * static_cast<std::int64_t>(milliseconds_per_day);
    tuning.sky_clock.anchor_game_day = sky_clock.number("anchor_game_hour") / 24.0;
    tuning.sky_clock.game_days_per_real_day = sky_clock.number("game_days_per_real_day");
    tuning.sky_clock.year = sky_clock.integer("year");
    if (!(tuning.sky_clock.game_days_per_real_day > 0.0)) {
        missing.push_back("sky_clock.game_days_per_real_day (positive: the tee book counts hub days)");
    }

    const section_reader golfer = section("golfer");
    tuning.golfer.speed_share_spread = golfer.number("speed_share_spread");
    tuning.golfer.face_spread_degrees = golfer.number("face_spread_degrees");
    tuning.golfer.path_spread_degrees = golfer.number("path_spread_degrees");
    tuning.golfer.strike_toe_spread_meters = golfer.number("strike_toe_spread_meters");
    tuning.golfer.strike_high_spread_meters = golfer.number("strike_high_spread_meters");
    tuning.golfer.spread_at_level_one = golfer.number("spread_at_level_one");
    tuning.golfer.overswing_spread = golfer.number("overswing_spread");
    tuning.golfer.mistimed_spread = golfer.number("mistimed_spread");
    tuning.golfer.early_strike_low_meters = golfer.number("early_strike_low_meters");
    tuning.golfer.late_speed_loss = golfer.number("late_speed_loss");
    tuning.golfer.late_strike_high_meters = golfer.number("late_strike_high_meters");
    tuning.golfer.natural_shape_spread = golfer.number("natural_shape_spread");
    tuning.golfer.natural_face_bias_degrees = golfer.number("natural_face_bias_degrees");
    tuning.golfer.curve_full_degrees = golfer.number("curve_full_degrees");
    tuning.golfer.ball_full = golfer.number("ball_full");
    tuning.golfer.flop_start_degrees = golfer.number("flop_start_degrees");
    tuning.golfer.flop_full_degrees = golfer.number("flop_full_degrees");
    tuning.golfer.word_threshold = golfer.number("word_threshold");

    const section_reader ball_hits = section("ball_hits");
    tuning.ball_hits.head_band_share = ball_hits.number("head_band_share");
    tuning.ball_hits.legs_band_share = ball_hits.number("legs_band_share");
    tuning.ball_hits.min_speed_mps = ball_hits.number("min_speed_mps");
    tuning.ball_hits.putt_speed_mps = ball_hits.number("putt_speed_mps");
    tuning.ball_hits.drive_speed_mps = ball_hits.number("drive_speed_mps");
    tuning.ball_hits.head_knockout_max = ball_hits.number("head_knockout_max");
    if (!(tuning.ball_hits.drive_speed_mps > tuning.ball_hits.putt_speed_mps)) {
        missing.push_back("ball_hits.drive_speed_mps (above putt_speed_mps)");
    }

    const section_reader knockout = section("knockout");
    tuning.knockout.body_minutes = knockout.number("body_minutes");
    tuning.knockout.body_half_width_meters = knockout.number("body_half_width_meters");
    tuning.knockout.body_height_meters = knockout.number("body_height_meters");

    const section_reader lightning = section("lightning");
    tuning.lightning.check_seconds = lightning.number("check_seconds");
    tuning.lightning.open_strike_hours = lightning.number("open_strike_hours");
    tuning.lightning.building_factor = lightning.number("building_factor");
    tuning.lightning.tree_factor = lightning.number("tree_factor");
    tuning.lightning.address_factor = lightning.number("address_factor");
    tuning.lightning.knockout_share = lightning.number("knockout_share");
    if (!(tuning.lightning.check_seconds > 0.0f)) {
        missing.push_back("lightning.check_seconds (above 0)");
    }
    if (!(tuning.lightning.open_strike_hours > 0.0f)) {
        missing.push_back("lightning.open_strike_hours (above 0)");
    }

    const section_reader lies = section("lies");
    tuning.lies.rough_grip_share = lies.number("rough_grip_share");
    tuning.lies.wet_grip_loss = lies.number("wet_grip_loss");
    tuning.lies.rough_speed_loss = lies.number("rough_speed_loss");
    tuning.lies.rough_face_close_per_loft = lies.number("rough_face_close_per_loft");
    tuning.lies.heavy_rough_grip_share = lies.number("heavy_rough_grip_share");
    tuning.lies.heavy_rough_speed_loss = lies.number("heavy_rough_speed_loss");
    tuning.lies.heavy_rough_face_close_per_loft = lies.number("heavy_rough_face_close_per_loft");
    tuning.lies.sand_grip_share = lies.number("sand_grip_share");
    tuning.lies.sand.speed_share = lies.number("explosion_speed_share");
    tuning.lies.sand.spin_share = lies.number("explosion_spin_share");
    tuning.lies.sand.entry_blend_degrees = lies.number("explosion_entry_blend_degrees");
    tuning.lies.sand.descent_blend_degrees = lies.number("explosion_descent_blend_degrees");
    tuning.lies.stance_ball_distance_meters = lies.number("stance_ball_distance_meters");
    tuning.lies.stance_width_meters = lies.number("stance_width_meters");
    tuning.lies.foot_length_meters = lies.number("foot_length_meters");
    tuning.lies.foot_width_meters = lies.number("foot_width_meters");
    tuning.lies.bunker_feet_dig_meters = lies.number("bunker_feet_dig_meters");
    tuning.lies.stance_tilt_share = lies.number("stance_tilt_share");
    tuning.lies.max_stance_degrees = lies.number("max_stance_degrees");

    if (!missing.empty()) {
        result.error = "game tuning is missing or has malformed fields:";
        for (const std::string& field : missing) {
            result.error += " " + field;
        }
        return result;
    }
    result.tuning = tuning;
    return result;
}
}

game_tuning_parse_result parse_game_tuning_from_text(const std::string& text) {
    const std::optional<json> root = parse_json(text);
    if (!root || !root->is_object()) {
        game_tuning_parse_result result;
        result.error = "game tuning is not a JSON object";
        return result;
    }
    return parse_game_tuning(*root);
}

game_tuning_parse_result parse_game_tuning_from_texts(const std::vector<std::string>& texts) {
    game_tuning_parse_result result;
    json merged = json::object();
    for (const std::string& text : texts) {
        const std::optional<json> file = parse_json(text);
        if (!file || !file->is_object()) {
            result.error = "a game tuning file is not a JSON object";
            return result;
        }
        for (const auto& [name, section] : file->items()) {
            if (merged.contains(name)) {
                result.error = "game tuning section " + name + " is in two files";
                return result;
            }
            merged[name] = section;
        }
    }
    return parse_game_tuning(merged);
}
