#include "doctest.h"

#include "net/online_config.h"

#include <cstdio>
#include <functional>
#include <numeric>
#include <set>

#include "audio/audio_manifest.h"
#include "game/item_catalog.h"
#include "game/loadout.h"
#include "game/prop_loader.h"

#include "core/book.h"
#include "core/god_menu.h"
#include "renderer/book_overlay.h"
#include "book_fixture.h"
#include "core/light_frame.h"
#include "core/look_tuning.h"
#include "core/weather_frame.h"
#include "core/startup_flow.h"
#include "core/vcr_frame.h"
#include "game/cart_path.h"
#include "game/content_files.h"
#include "game/delivery.h"
#include "game/place_definition.h"
#include "game/course_loader.h"
#include "game/course_session.h"
#include "game/hub_scene.h"
#include "game/hub_session.h"
#include "game/interactables.h"
#include "game/movement_step.h"
#include "game/course_world_loader.h"
#include "game/hole_sign.h"
#include "game/hole_loader.h"
#include "game/lighting_loader.h"
#include "game/json_util.h"
#include "game/net_types.h"
#include "game/picture_loader.h"
#include "game/reward_rules.h"
#include "game/skill_catalog.h"
#include "game/scorecard.h"
#include "game/shot_simulation.h"
#include "game/sky_clock.h"
#include "game/sun_lighting.h"
#include "game/weather_lighting.h"
#include "game/text_assets.h"
#include "game/text_ids.h"
#include "game/tuning_loader.h"
#include "physics/ground_mesh.h"
#include "physics/vector_math.h"
#include "game/play_area.h"
#include "renderer/bmp_image.h"
#include "renderer/course_map_overlay.h"
#include "renderer/flagstick_shadow.h"
#include "renderer/hole_sign_face.h"
#include "renderer/hud_overlay.h"
#include "renderer/lighting_uniforms.h"
#include "renderer/menu_overlay.h"
#include "renderer/online_overlay.h"
#include "renderer/overlay_batch.h"
#include "renderer/overlay_raster.h"
#include "renderer/picture_size.h"
#include "renderer/pixel_font.h"
#include "renderer/scattered_light.h"
#include "renderer/scene_haze.h"
#include "renderer/scene_lights.h"
#include "renderer/scorecard_overlay.h"
#include "renderer/ui_rect.h"
#include "renderer/vcr_overlay.h"

#include "test_support.h"

#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vector_relational.hpp>

TEST_CASE("the shipped content loads") {
    const game_content_load_result result = load_game_content(asset_root());
    REQUIRE(result.content.has_value());
    CHECK(result.error.empty());
    CHECK(!result.content->courses.empty());
    CHECK(!result.content->skills.skills.empty());
}

TEST_CASE("missing content is reported, not filled in") {
    const game_content_load_result result = load_game_content(fixture_root());
    CHECK(!result.content.has_value());
    CHECK(result.error.find(tuning_path) != std::string::npos);
}

TEST_CASE("game tuning names every missing field") {
    const game_tuning_parse_result empty = parse_game_tuning_from_text("{}");
    CHECK(!empty.tuning.has_value());
    CHECK(empty.error.find("ball.stop_speed") != std::string::npos);
    CHECK(empty.error.find("camera.walking_eye_height") != std::string::npos);
    CHECK(empty.error.find("terrain.relief_scale") != std::string::npos);
    CHECK(empty.error.find("terrain.relief_shape_meters") != std::string::npos);
    CHECK(empty.error.find("terrain.green_relief_scale") != std::string::npos);
    CHECK(empty.error.find("terrain.green_relief_blend_distance") != std::string::npos);
    CHECK(!parse_game_tuning_from_text("not json").tuning.has_value());
}

namespace {
// The shipped tuning files' texts, with `find` (in exactly one of them)
// replaced by `replacement`.
std::vector<std::string> shipped_tuning_with(const std::string& find, const std::string& replacement) {
    std::vector<std::string> texts = json_texts_in_directory(std::filesystem::path(asset_root()) / tuning_path);
    int edited = 0;
    for (std::string& text : texts) {
        const std::size_t at = text.find(find);
        if (at != std::string::npos) {
            text.replace(at, find.size(), replacement);
            ++edited;
        }
    }
    CHECK(edited == 1);
    return texts;
}
}

TEST_CASE("game tuning is split over files, each section in one") {
    const std::vector<std::string> shipped = json_texts_in_directory(std::filesystem::path(asset_root()) / tuning_path);
    REQUIRE(shipped.size() > 1U);
    REQUIRE(parse_game_tuning_from_texts(shipped).tuning.has_value());

    std::vector<std::string> twice = shipped;
    twice.push_back(R"({"cart": {}})");
    const game_tuning_parse_result result = parse_game_tuning_from_texts(twice);
    CHECK(!result.tuning.has_value());
    CHECK(result.error.find("cart") != std::string::npos);

    std::vector<std::string> broken = shipped;
    broken.push_back("[]");
    CHECK(!parse_game_tuning_from_texts(broken).tuning.has_value());
}

TEST_CASE("game tuning needs every lie number") {
    const game_tuning_parse_result result =
        parse_game_tuning_from_texts(shipped_tuning_with("\"rough_grip_share\"", "\"rough_grip\""));
    CHECK(!result.tuning.has_value());
    CHECK(result.error.find("lies.rough_grip_share") != std::string::npos);
}

TEST_CASE("tuning curves and profiles refuse numbers beyond a float") {
    const game_tuning_parse_result curve =
        parse_game_tuning_from_texts(shipped_tuning_with("\"speed_share\": [[0.0, 0.0]", "\"speed_share\": [[0.0, 1e100]"));
    CHECK(!curve.tuning.has_value());
    CHECK(curve.error.find("swing.speed_share") != std::string::npos);
    const game_tuning_parse_result profile =
        parse_game_tuning_from_texts(shipped_tuning_with("\"height_profile\": [[0.03, 0.0]", "\"height_profile\": [[1e100, 0.0]"));
    CHECK(!profile.tuning.has_value());
    CHECK(profile.error.find("wind.height_profile") != std::string::npos);
}

TEST_CASE("the shipped sky clock runs from its anchor date, every course on its own date") {
    const game_tuning& tuning = shipped_content().tuning;
    CHECK(tuning.sky_clock.anchor_unix_ms % 86400000LL == 0);
    CHECK(tuning.sky_clock.anchor_unix_ms > 0);
    CHECK(tuning.sky_clock.anchor_game_day >= 0.0);
    CHECK(tuning.sky_clock.anchor_game_day < 1.0);
    CHECK(tuning.sky_clock.game_days_per_real_day > 0.0);
    CHECK(tuning.sky_clock.year == 1989);

    const std::string date = "\"anchor_real_date\": \"" + std::string(10, '?');
    const std::vector<std::string> shipped = json_texts_in_directory(std::filesystem::path(asset_root()) / tuning_path);
    std::string anchor;
    for (const std::string& text : shipped) {
        const std::size_t at = text.find("\"anchor_real_date\": \"");
        if (at != std::string::npos) {
            anchor = text.substr(at, date.size());
        }
    }
    REQUIRE(!anchor.empty());
    const game_tuning_parse_result result =
        parse_game_tuning_from_texts(shipped_tuning_with(anchor, "\"anchor_real_date\": \"2026-13-01"));
    CHECK(!result.tuning.has_value());
    CHECK(result.error.find("sky_clock.anchor_real_date") != std::string::npos);

    // Each Danish course is played on its own day of the year, on Danish
    // summer time (UTC+2) from the end of March to the end of October, else
    // winter time (UTC+1), the year's seasons spread among them.
    const std::vector<course_definition> courses = load_courses(asset_root()).value.value_or(std::vector<course_definition>{});
    REQUIRE(!courses.empty());
    std::vector<int> days;
    bool winter = false;
    bool summer = false;
    for (const course_definition& course : courses) {
        const int day = day_of_year(course.sky.month, course.sky.day);
        CHECK(std::find(days.begin(), days.end(), day) == days.end());
        days.push_back(day);
        const bool summer_time = day >= day_of_year(3, 29) && day <= day_of_year(10, 25);
        CHECK(course.sky.utc_offset_hours == (summer_time ? 2.0f : 1.0f));
        CHECK(course.sky.lowest_sun_deg == -90.0f);
        winter = winter || course.sky.month == 12 || course.sky.month <= 2;
        summer = summer || (course.sky.month >= 6 && course.sky.month <= 8);
    }
    CHECK(winter);
    CHECK(summer);

    // Their clocks are spread round the day: at any moment one course is
    // near sunrise, another at noon, another at night.
    std::vector<float> shifts;
    for (const course_definition& course : courses) {
        shifts.push_back(course.sky.clock_shift_hours);
    }
    std::sort(shifts.begin(), shifts.end());
    float widest_gap = 24.0f - shifts.back() + shifts.front();
    for (std::size_t i = 1; i < shifts.size(); ++i) {
        widest_gap = std::max(widest_gap, shifts[i] - shifts[i - 1]);
    }
    CHECK(widest_gap <= 2.0f);
}

TEST_CASE("the shipped lighting loads, and its daylight shows the scene as it was drawn") {
    const std::optional<lighting_palette> palette = load_lighting(asset_root());
    REQUIRE(palette.has_value());
    CHECK(palette->keys.front().sun_elevation_deg <= -18.0f);
    // From the last key up, unlit things show their colours as drawn, under
    // each course's own sky and haze.
    const lighting_key day = lighting_at(*palette, 60.0f);
    CHECK(near(day.ambient_sky + day.sun_color, glm::vec3(1.0f), 0.0001f));
    CHECK(day.sky_blend == 0.0f);
    CHECK(day.haze_tint == glm::vec3(1.0f));
    // The camcorder records daylight as it is: no exposure shift, cast,
    // gain-up noise or lost colour.
    CHECK(day.exposure == 1.0f);
    CHECK(day.white_balance == glm::vec3(1.0f));
    CHECK(day.gain_noise == 0.0f);
    CHECK(day.saturation == 1.0f);
    // Night is darker than day, everywhere.
    const lighting_key night = lighting_at(*palette, -90.0f);
    CHECK(glm::all(glm::lessThan(night.ambient_sky, day.ambient_sky)));
    CHECK(glm::all(glm::lessThan(night.ambient_ground, day.ambient_ground)));
    CHECK(glm::all(glm::lessThan(night.sky_zenith, day.sky_zenith)));
    CHECK(glm::all(glm::lessThan(night.haze_tint, day.haze_tint)));
    // And grainier, with less colour, the camera's gain turned up.
    CHECK(night.gain_noise > day.gain_noise);
    CHECK(night.saturation < day.saturation);
    // The sun is the one thing far past white, for the camcorder to clip, bloom and smear.
    CHECK(palette->sky.sun_brightness > 1.0f);
}

TEST_CASE("the shipped mist lies over the course at dawn, thickens in fog and is a veil by noon") {
    const std::optional<lighting_palette> palette = load_lighting(asset_root());
    REQUIRE(palette.has_value());
    // How much of the ground `meters` off the mist hides from a golfer's eye
    // on the lowest ground, and of a tree top 20 m up as far off.
    const auto hidden = [](const lighting_key& key, const float height, const float meters = 200.0f) {
        render_lighting lighting;
        lighting.mist_height_meters = key.mist_height_meters;
        lighting.mist_density = key.mist_density;
        scene_haze haze;
        haze.full_distance = 1000.0f;
        haze.eye = glm::vec3(0.0f, 1.6f, 0.0f);
        const frame_lighting_block block = make_frame_lighting_block(lighting, haze, {});
        return haze_at(block, glm::vec3(0.0f, height, meters));
    };
    const lighting_key dawn = lighting_at(*palette, 2.0f);
    const lighting_key noon = lighting_at(*palette, 50.0f);
    // At noon the view fades out within a kilometre, yet a 500 m shot still shows through.
    CHECK(hidden(noon, 0.0f, 1000.0f) > 0.7f);
    CHECK(hidden(noon, 0.0f, 500.0f) < 0.6f);
    CHECK(hidden(dawn, 0.0f) > 0.5f);
    CHECK(hidden(dawn, 20.0f) < hidden(dawn, 0.0f) - 0.2f);
    const lighting_key foggy = weathered_lighting(noon, palette->weather, shown_weather{0.0f, 0.0f, 1.0f, 0.0f, 0.0f});
    const lighting_key rainy = weathered_lighting(noon, palette->weather, shown_weather{1.0f, 1.0f, 0.0f, 0.0f, 1.0f});
    CHECK(hidden(foggy, 0.0f) > 0.5f);
    CHECK(rainy.mist_density > noon.mist_density);
}

namespace {
// The brighter's luminance over the darker's, each with a little flare.
float luminance_contrast(const glm::vec3& a, const glm::vec3& b) {
    const float flare = 0.05f;
    const float high = std::max(luminance(a), luminance(b)) + flare;
    const float low = std::min(luminance(a), luminance(b)) + flare;
    return high / low;
}
}

TEST_CASE("the ball stands out on the grass and the flag against the sky at every time of day") {
    constexpr float min_readable_contrast = 1.6f;
    const std::optional<lighting_palette> palette = load_lighting(asset_root());
    REQUIRE(palette.has_value());
    const scene_colors& colors = palette->colors;
    // Under a clear sky, a grey one, and the heaviest rain on soaked ground
    // (game/weather_lighting.h).
    for (const shown_weather& weather : {shown_weather{}, shown_weather{1.0f, 0.0f, 0.0f, 0.0f, 0.0f}, shown_weather{1.0f, 1.0f, 0.0f, 0.0f, 1.0f}}) {
        const weather_haze thick = haze_under_weather(palette->weather, weather);
        const float wet = glm::mix(1.0f, palette->weather.wet_albedo, weather.wetness);
        for (const lighting_key& clear_key : palette->keys) {
            const lighting_key key = weathered_lighting(clear_key, palette->weather, weather);
            // The most light on open ground (lighting.glsl): the sky's from above
            // and the sun's at most. The ball lying there takes the same light,
            // the flag its share of it, each never below its glow floor.
            const glm::vec3 light = glm::min(key.ambient_sky + key.sun_color, glm::vec3(1.0f));
            const glm::vec3 fairway = colors.ground.fairway * wet * light;
            const glm::vec3 ball = colors.markers.ball * glm::max(light, glm::vec3(colors.glow.ball));
            CHECK(luminance_contrast(ball, fairway) >= min_readable_contrast);
            const glm::vec3 flag = colors.markers.flag * glm::max(light, glm::vec3(colors.glow.flag));
            for (const course_definition& course : shipped_content().courses) {
                // The sky at the horizon: the course's haze, giving way to the
                // palette's tint of it as far as the key's sky blend
                // (backdrop.frag), greyed by the weather.
                const glm::vec3 haze = greyed(course.backdrop.haze_color, thick.grey);
                const glm::vec3 sky = glm::mix(haze, haze * key.haze_tint, key.sky_blend);
                CHECK(luminance_contrast(flag, sky) >= min_readable_contrast);
            }
        }
    }
}

TEST_CASE("a green's short turf is finer, calmer and no brighter than a fairway's, and the lamps' light on it is capped below white") {
    const std::optional<lighting_palette> palette = load_lighting(asset_root());
    REQUIRE(palette.has_value());
    const grass_style& grass = palette->grass;
    CHECK(grass.fibre_green_meters < grass.fibre_fairway_meters);
    CHECK(grass.fibre_green_shade <= grass.fibre_fairway_shade);
    CHECK(grass.fibre_green_slope <= grass.fibre_fairway_slope);
    // The rough's blades are the loudest turf.
    CHECK(grass.fibre_fairway_shade < grass.patch_share);
    // Close-mown turf is a little darker: under one light the green never outshines the fairway.
    CHECK(luminance(palette->colors.ground.green) <= luminance(palette->colors.ground.fairway));
    // Past this the green's brightest channel, under the sky's light, reaches white and the camcorder clips it.
    const lighting_key night = lighting_at(*palette, -90.0f);
    const glm::vec3 green = palette->colors.ground.green;
    CHECK(std::max({green.r, green.g, green.b}) * (night.ambient_sky.g + grass.lamp_light_cap) <= 1.0f);
}

TEST_CASE("at night the ball glows past white and the green's floodlights lift the cup off its green") {
    constexpr float min_readable_contrast = 1.6f;
    const std::optional<lighting_palette> palette = load_lighting(asset_root());
    REQUIRE(palette.has_value());
    const scene_colors& colors = palette->colors;
    const night_light_style& lights = palette->night_lights;
    const lighting_key night = lighting_at(*palette, -90.0f);
    REQUIRE(night_light_share(lights, night.sun_elevation_deg) == 1.0f);
    // Past white, for the camcorder to bloom; and the lamps' faces too.
    const glm::vec3 ball = colors.markers.ball;
    CHECK(night_glow_floors(colors.glow, lights, 1.0f).ball * std::max({ball.r, ball.g, ball.b}) > 1.0f);
    CHECK(luminance(lights.floodlight.color * lights.lamp_glow) > 1.0f);

    // Every green's floodlights on its cup (lighting.glsl's light_reaching),
    // as the shipped tuning stands them round the fixture holes: on the green,
    // which faces up, and on the cup, which takes them unlit.
    game_state game = started_game(fixture_hub_course());
    refresh_static_anchor_cache(game);
    REQUIRE(game.static_anchors.pins.size() == game.course_holes.size());
    const auto smooth = [](const float edge0, const float edge1, const float x) {
        const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    const float cone_edge = std::cos(glm::radians(lights.floodlight_cone_deg));
    const float cone_full = std::cos(glm::radians(lights.floodlight_cone_deg - lights.floodlight_soft_deg));
    const glm::vec3 sky = glm::min(night.ambient_sky + night.sun_color, glm::vec3(1.0f));
    for (std::size_t hole = 0; hole < game.course_holes.size(); ++hole) {
        const glm::vec3 pin = game.static_anchors.pins[hole];
        glm::vec3 on_green(0.0f);
        glm::vec3 on_cup(0.0f);
        int green_lamps = 0;
        for (const floodlight& lamp : game.area.floodlights) {
            if (lamp.area_hole != hole || lamp.target != floodlight_target::green) {
                continue;
            }
            ++green_lamps;
            const glm::vec3 to = lamp.lamp - pin;
            const glm::vec3 towards = glm::normalize(to);
            const float reach = std::clamp(1.0f - glm::dot(to, to) / (lights.floodlight.radius * lights.floodlight.radius), 0.0f, 1.0f);
            const glm::vec3 light = lights.floodlight.color * lights.floodlight.intensity * reach * reach *
                smooth(cone_edge, cone_full, glm::dot(-towards, lamp.aim));
            on_cup += light;
            on_green += light * std::max((towards.y + 0.25f) / 1.25f, 0.0f);
        }
        CHECK(green_lamps >= 1);
        const glm::vec3 green = colors.ground.green * (night.ambient_sky + on_green);
        // The fairway under the same light at the pin is the brighter turf.
        CHECK(luminance(green) <= luminance(colors.ground.fairway * (night.ambient_sky + on_green)));
        const glm::vec3 cup = colors.markers.cup * (glm::max(sky, glm::vec3(colors.glow.cup)) + on_cup);
        CHECK(luminance(green) > luminance(colors.ground.green * night.ambient_sky) * 2.0f);
        CHECK(luminance_contrast(green, cup) >= 2.0f * min_readable_contrast);
        // And the flag over it.
        const glm::vec3 flag = colors.markers.flag * (glm::max(sky, glm::vec3(colors.glow.flag)) + on_cup);
        CHECK(luminance_contrast(flag, colors.ground.green * night.ambient_sky) >= min_readable_contrast);
    }
}

TEST_CASE("in fog and rain at night the ball on a floodlit green stands out, looking at it through the lamps' beams") {
    constexpr float min_readable_contrast = 1.6f;
    const std::optional<lighting_palette> palette = load_lighting(asset_root());
    REQUIRE(palette.has_value());
    const scene_colors& colors = palette->colors;
    const lighting_key night = lighting_at(*palette, -90.0f);
    const glow_floors glow = night_glow_floors(colors.glow, palette->night_lights, 1.0f);
    game_state game = started_game(fixture_hub_course());
    refresh_static_anchor_cache(game);
    REQUIRE(game.static_anchors.pins.size() == game.course_holes.size());
    const course_backdrop& backdrop = shipped_content().courses.front().backdrop;
    // The heaviest rain on soaked ground, and the thickest fog.
    for (const shown_weather& weather : {shown_weather{1.0f, 1.0f, 0.0f, 0.0f, 1.0f}, shown_weather{0.0f, 0.0f, 1.0f, 0.0f, 0.0f}}) {
        const lighting_key key = weathered_lighting(night, palette->weather, weather);
        for (std::size_t hole = 0; hole < game.course_holes.size(); ++hole) {
            const glm::vec3 pin = game.static_anchors.pins[hole];
            const auto lamp = std::find_if(game.area.floodlights.begin(), game.area.floodlights.end(), [hole](const floodlight& light) {
                return light.area_hole == hole && light.target == floodlight_target::green;
            });
            REQUIRE(lamp != game.area.floodlights.end());
            // Standing 25 m back from the pin, looking past it towards the
            // lamp, into the beam's forward glow.
            const glm::vec3 back = safe_normalize(horizontal(pin - lamp->lamp), glm::vec3(0.0f, 0.0f, 1.0f));
            const glm::vec3 eye = pin + back * 25.0f + world_up * 1.6f;
            render_data data;
            data.lighting.ambient_sky = key.ambient_sky;
            data.lighting.night_lights = 1.0f;
            add_frame_lights(data, game, *palette, tree_shadow_cache{});
            data.lighting.weather = make_render_sky_weather(weather, palette->weather);
            data.lighting.mist_height_meters = key.mist_height_meters;
            data.lighting.mist_density = key.mist_density;
            scene_haze haze = weathered_haze(make_scene_haze(backdrop, 1.0f, eye, 0.0f, key.haze_tint),
                                             haze_under_weather(palette->weather, weather));
            // At its thickest: the green in the course's lowest hollow.
            haze.mist_floor = pin.y;
            const frame_lighting_block block = make_frame_lighting_block(data.lighting, haze, nearest_scene_lights(data.lights, eye));
            // As lighting.glsl's hazed: faded into the haze, the beams' glow over it.
            const auto seen = [&block, &eye](const glm::vec3& color, const glm::vec3& at) {
                return glm::mix(color, haze_toward(block, glm::normalize(at - eye)), haze_at(block, at)) + scattered_light(block, at);
            };
            // The ball short of the pin takes the lamps' light unlit
            // (world_marker.vert); the green past it, facing up.
            const glm::vec3 ball_at = pin + back * 0.3f + world_up * 0.02f;
            const glm::vec3 green_at = pin - back * 1.5f;
            glm::vec3 on_ball(0.0f);
            glm::vec3 on_green(0.0f);
            for (std::size_t i = 0; i < max_scene_lights; ++i) {
                on_ball += light_reaching(block, i, ball_at).light;
                const reaching_light reaching = light_reaching(block, i, green_at);
                on_green += reaching.light * std::max((reaching.towards.y + 0.25f) / 1.25f, 0.0f);
            }
            const glm::vec3 sky = glm::min(key.ambient_sky, glm::vec3(1.0f));
            const glm::vec3 ball = colors.markers.ball * (glm::max(sky, glm::vec3(glow.ball)) + on_ball);
            const float wet = glm::mix(1.0f, palette->weather.wet_albedo, weather.wetness);
            const glm::vec3 green = colors.ground.green * wet * (key.ambient_sky + on_green);
            CHECK(luminance_contrast(seen(ball, ball_at), seen(green, green_at)) >= min_readable_contrast);
        }
    }
}

TEST_CASE("the shipped bag is fourteen clubs, longest first, each faster off the face than the next") {
    const game_content& content = shipped_content();
    const std::vector<club_definition>& clubs = content.clubs;
    const std::vector<std::string> labels{"DR", "3W", "5W", "4H", "5I", "6I", "7I", "8I", "9I", "PW", "GW", "SW", "LW", "P"};
    REQUIRE(clubs.size() == labels.size());
    const audio_manifest manifest = *load_audio_manifest_from_file(asset_root() + "/" + sounds_path).manifest;
    const auto has_sound = [&manifest](const std::string& id) {
        return std::any_of(manifest.sounds.begin(), manifest.sounds.end(),
                           [&id](const audio_sound_definition& sound) { return sound.id == id; });
    };
    for (std::size_t i = 0; i < clubs.size(); ++i) {
        CHECK(clubs[i].label == labels[i]);
        CHECK(has_sound(clubs[i].hit_sound));
        CHECK(has_sound(clubs[i].mishit_sound));
    }
    CHECK(clubs.back().club_class == "putter");
    const ball_on_lie teed{ball_lie::tee, {}, 0.0f};
    for (std::size_t i = 0; i + 2 < clubs.size(); ++i) {
        const float faster =
            club_strike(clubs[i], stock_swing(clubs[i], content.tuning, 1.0f, ball_lie::tee), teed, content.tuning).launch.ball_speed;
        const float slower =
            club_strike(clubs[i + 1], stock_swing(clubs[i + 1], content.tuning, 1.0f, ball_lie::tee), teed, content.tuning)
                .launch.ball_speed;
        CHECK(faster > slower);
    }
}

// Lit pixels that differ between two glyphs, the narrower padded on the right.
int glyph_difference(const pixel_font_data& font, const char32_t a, const char32_t b) {
    const pixel_glyph& left = find_glyph(font, a);
    const pixel_glyph& right = find_glyph(font, b);
    const int width = std::max(left.width, right.width);
    const auto lit = [&font](const pixel_glyph& glyph, const int x, const int y) {
        return x < glyph.width && glyph.pixels[static_cast<std::size_t>(y * glyph.width + x)] != 0;
    };
    int difference = 0;
    for (int y = 0; y < font.height; ++y) {
        for (int x = 0; x < width; ++x) {
            difference += lit(left, x, y) != lit(right, x, y) ? 1 : 0;
        }
    }
    return difference;
}

constexpr int least_glyph_difference = 3;

TEST_CASE("the shipped font tells look-alike characters apart") {
    const pixel_font_data& font = shipped_text_assets().font;
    const std::vector<std::pair<char32_t, char32_t>> look_alikes{
        {U'S', U'5'}, {U'S', U'8'}, {U'S', U'6'}, {U'O', U'0'}, {U'D', U'0'}, {U'D', U'O'}, {U'O', U'Q'},
        {U'Q', U'0'}, {U'B', U'8'}, {U'Z', U'2'}, {U'I', U'1'}, {U'G', U'6'}, {U'5', U'6'}, {U'6', U'8'},
        {U'U', U'V'}, {U'U', U'O'}, {U'O', U'\u00D8'}, {U'0', U'\u00D8'}, {U'E', U'F'}, {U'P', U'R'},
        {U'F', U'P'}, {U'B', U'D'}, {U'H', U'4'}, {U'C', U'G'}, {U'3', U'8'}, {U'9', U'8'}, {U'7', U'1'}};
    for (const auto& [a, b] : look_alikes) {
        REQUIRE(font_has_glyph(font, a));
        REQUIRE(font_has_glyph(font, b));
        CHECK(glyph_difference(font, a, b) >= least_glyph_difference);
    }
}

TEST_CASE("the shipped clubs' labels are unique and can't be misread as each other") {
    const pixel_font_data& font = shipped_text_assets().font;
    const std::vector<club_definition>& clubs = shipped_content().clubs;
    for (std::size_t i = 0; i < clubs.size(); ++i) {
        for (std::size_t j = i + 1; j < clubs.size(); ++j) {
            const std::string& a = clubs[i].label;
            const std::string& b = clubs[j].label;
            CHECK(a != b);
            if (a.size() != b.size()) {
                continue;
            }
            bool told_apart = false;
            for (std::size_t c = 0; c < a.size(); ++c) {
                told_apart = told_apart || glyph_difference(font, static_cast<char32_t>(a[c]), static_cast<char32_t>(b[c])) >= least_glyph_difference;
            }
            CHECK(told_apart);
        }
    }
}

TEST_CASE("the favourite colour setting offers any, and one tile per bag and cart paint") {
    const setting_definition* colour = find_setting(shipped_content().settings, setting_favourite_colour);
    REQUIRE(colour != nullptr);
    const std::optional<lighting_palette> palette = load_lighting(asset_root());
    REQUIRE(palette.has_value());
    const figure_colors& figures = palette->colors.figures;
    CHECK(colour->min == 0);
    CHECK(static_cast<std::size_t>(colour->max) == figures.bag_paints.size());
    CHECK(colour->value_keys.size() == figures.bag_paints.size() + 1);
    CHECK(figures.cart_paints.size() == figures.bag_paints.size());
    // Every bag a darker shade of its cart's colour.
    for (std::size_t i = 0; i < figures.bag_paints.size(); ++i) {
        CHECK(luminance(figures.bag_paints[i]) < luminance(figures.cart_paints[i]));
    }
}

TEST_CASE("the tracer colour setting offers one tile per flight path colour") {
    const setting_definition* tracer = find_setting(shipped_content().settings, setting_tracer_colour);
    REQUIRE(tracer != nullptr);
    const std::vector<glm::vec3>& colors = shipped_content().tuning.flight_path.colors;
    CHECK(tracer->min == 0);
    CHECK(tracer->step == 1);
    CHECK(static_cast<std::size_t>(tracer->max) + 1 == colors.size());
    CHECK(tracer->value_keys.size() == colors.size());
}

TEST_CASE("every reward pays into a listed skill") {
    const game_content& content = shipped_content();
    CHECK(unpayable_skill(content.skills, content.rewards, content.items).empty());
    CHECK(!parse_rewards_from_text("{}").has_value());
}

TEST_CASE("every shot pays golf swing and strength, both listed skills") {
    const game_content& content = shipped_content();
    const std::optional<std::string> text = read_text_file(asset_root() + "/" + rewards_path);
    REQUIRE(text.has_value());
    const std::optional<reward_rules> parsed = parse_rewards_from_text(*text);
    REQUIRE(parsed.has_value());
    const std::vector<std::string> shot_skills{"golf_swing", "strength"};
    CHECK(parsed->shot.skill_ids == shot_skills);
    CHECK(content.rewards.shot.skill_ids == shot_skills);
    CHECK(content.rewards.shot.xp > 0);
    for (const std::string& skill_id : shot_skills) {
        const skill_definition* skill = find_skill(content.skills, skill_id);
        REQUIRE(skill != nullptr);
        CHECK(!skill->retired);
    }
}

// The last shipped curves (tests/fixtures/progression/shipped_curves.json):
// a curve is never removed and never asks more XP for a level than it did,
// so no player loses a level they reached. Raising one is an owner's
// decision, made by updating that copy with it.
TEST_CASE("no shipped curve takes a level away") {
    const skill_catalog& shipped = shipped_content().skills;
    const std::optional<std::string> skills_text = read_text_file(asset_root() + "/" + skills_path);
    const std::optional<std::string> frozen_text = read_text_file(fixture_root() + "/progression/shipped_curves.json");
    REQUIRE(skills_text.has_value());
    REQUIRE(frozen_text.has_value());
    const std::optional<skill_catalog> frozen = parse_skill_catalog_from_text(*skills_text, *frozen_text);
    REQUIRE(frozen.has_value());
    for (const auto& [id, before] : frozen->curves) {
        REQUIRE(shipped.curves.count(id) == 1U);
        const level_curve& now = shipped.curves.at(id);
        CHECK(now.level_xp.size() >= before.level_xp.size());
        for (std::size_t level = 0; level < before.level_xp.size() && level < now.level_xp.size(); ++level) {
            CHECK(now.level_xp[level] <= before.level_xp[level]);
        }
    }
}

TEST_CASE("every shipped item looks like a model of its kind, plays a sound there is and is named in the string table") {
    const game_content& content = shipped_content();
    const prop_catalog& props = test_props();
    const audio_manifest manifest = *load_audio_manifest_from_file(asset_root() + "/" + sounds_path).manifest;
    const auto has_sound = [&manifest](const std::string& id) {
        return std::any_of(manifest.sounds.begin(), manifest.sounds.end(),
                           [&id](const audio_sound_definition& sound) { return sound.id == id; });
    };
    const text_assets& text = shipped_text_assets();
    const std::map<item_kind, std::string> model_kind{
        {item_kind::smokable, "cigarette"}, {item_kind::drinkable, "can"}, {item_kind::cart, "cart"}, {item_kind::trinket, "trinket"},
        {item_kind::club, "club"}, {item_kind::bag, "bag"}};
    REQUIRE(!content.items.items.empty());
    for (const auto& [id, item] : content.items.items) {
        const auto model = props.find(item.model);
        REQUIRE(model != props.end());
        CHECK(model->second.kind == model_kind.at(item.kind));
        CHECK(text.strings.entries.count(item.name) == 1U);
        if (item.use) {
            CHECK(has_sound(item.use->sound));
        }
    }
    // The defaults fit, and what hangs on the cart hangs at a mount its model has.
    const loadout& defaults = content.default_loadout;
    CHECK(loadout_fits(defaults, content.items));
    const prop_model& cart = props.at(content.items.find(defaults.cart)->model);
    for (const auto& [mount, trinket] : defaults.cart_mounts) {
        CHECK(cart.mounts.count(mount) == 1U);
    }
    // The steering wheel is before the driver, who sits seat_offset to the cart's left.
    CHECK(near(cart.point("steering_wheel").x, content.tuning.cart.seat_offset, 0.0001f));
    // Every club looks like a club.
    for (const club_definition& club : content.clubs) {
        REQUIRE(props.count(club.model) == 1U);
        CHECK(props.at(club.model).kind == "club");
    }
}

TEST_CASE("holes default what they omit and refuse what is malformed, naming it") {
    const std::optional<hole_data> hole = parse_hole_from_text(R"({
      "id": "tree_hole", "par": 4,
      "tee": [0, 0, 0], "pin": [0, 0, 40],
      "spline": { "control_points": [[0, 0, 0], [0, 0, 40]], "width": 12, "rough_width": 24 },
      "trees": [ { "position": [14, 0, 20], "leaf_radius": 2.5 } ],
      "material_zones": [ { "type": "bunker", "outline": [[0, 18], [3, 18], [3, 21]] } ]
    })").value;
    REQUIRE(hole.has_value());
    CHECK(hole->name == "tree_hole");
    CHECK(hole->par == 4);
    CHECK(near(hole->spline.rough_width, 24.0f));
    REQUIRE(hole->trees.size() == 1U);
    CHECK(near(hole->trees[0].shape.trunk_radius, default_tree_shape.trunk_radius));
    CHECK(near(hole->trees[0].shape.leaf_radius, 2.5f));
    REQUIRE(hole->material_zones.size() == 1U);
    CHECK(hole->material_zones[0].type == material_zone_type::bunker);

    const std::optional<hole_data> bare = parse_hole_from_text(R"({
      "tee": [0, 0, 0], "pin": [0, 0, 40], "spline": { "control_points": [[0, 0, 0], [0, 0, 40]], "width": 12 }
    })").value;
    REQUIRE(bare.has_value());
    CHECK(near(bare->spline.rough_width, 12.0f));
    CHECK(bare->par == default_hole_par);
    CHECK(bare->tee_box);
    CHECK(bare->ribbon_fairway);
    CHECK(bare->trees.empty());
    CHECK(bare->material_zones.empty());

    CHECK(!parse_hole_from_text(R"({"tee": [0, 0, 0], "pin": [0, 0, 40], "spline": {"control_points": [[0, 0, 0]], "width": 12}})").value);
    CHECK(!parse_hole_from_text(R"({"tee": [0, 0, 0], "pin": [0, 0, 40], "spline": {"control_points": [[0, 0, 0], [0, 0, 9]], "width": 0}})").value);

    // One malformed entry or optional field refuses the whole hole, saying where.
    const std::string start = R"({"tee": [0, 0, 0], "pin": [0, 0, 40], "spline": {"control_points": [[0, 0, 0], [0, 0, 40]], "width": 12})";
    const auto refused = [&start](const std::string& rest, const std::string& where) {
        const parsed<hole_data> parsed_hole = parse_hole_from_text(start + rest + "}");
        return !parsed_hole.value && parsed_hole.error.rfind(where + ":", 0) == 0;
    };
    CHECK(refused(R"(, "trees": [{"position": [1, 0, 1]}, {"position": ["bad", 0, 20]}])", "trees[1].position"));
    CHECK(refused(R"(, "trees": [{"position": [1, 0, 1], "trunk_height": "tall"}])", "trees[0].trunk_height"));
    CHECK(refused(R"(, "trees": [{"position": [1, 0, 1], "leaf_radius": 0}])", "trees[0].leaf_radius"));
    CHECK(refused(R"(, "trees": {"position": [1, 0, 1]})", "trees"));
    CHECK(refused(R"(, "material_zones": [{"type": "lava", "outline": [[0, 18], [3, 18], [3, 21]]}])", "material_zones[0].type"));
    CHECK(refused(R"(, "material_zones": [{"outline": [[0, 18], [3, 18], [3, 21]]}])", "material_zones[0].type"));
    CHECK(refused(R"(, "material_zones": [{"type": "water", "outline": [[0, 18], [3, 18], [3, 1e100]]}])", "material_zones[0].outline[2]"));
    CHECK(refused(R"(, "par": "four")", "par"));
    CHECK(refused(R"(, "par": 0)", "par"));
    CHECK(refused(R"(, "tee_box": "yes")", "tee_box"));
}

TEST_CASE("courses list holes by id or path") {
    const std::optional<course_definition> course = load_course(fixture_root(), fixture_hub_folder);
    REQUIRE(course.has_value());
    CHECK(course->id == "fixture_hub");
    CHECK(course->name == "Fixture Hub");
    // The manifest's references are written in its folder; loaded, they are
    // under the asset root.
    const std::string folder = fixture_hub_folder;
    CHECK(course->world == folder + "/world.json");
    CHECK((course->holes == std::vector<std::string>{folder + "/holes/test.json", folder + "/holes/test2.json",
                                                     folder + "/holes/test3.json"}));
    CHECK(course->backdrop.sky == folder + "/sky.bmp");
    CHECK(course->backdrop.land == folder + "/land.bmp");
    CHECK(near(course->backdrop.haze_color.z, 0.83f));
    CHECK(near(course->backdrop.haze_amount, 1.0f));
    CHECK(near(course->backdrop.haze_distance, 500.0f));
    CHECK(course_hole_path("root", *course, 0) ==
          (std::filesystem::path("root") / folder / "holes" / "test.json").make_preferred().string());
    CHECK(course_hole_path("root", *course, 3).empty());

    const std::optional<course_definition> as_written = parse_course_from_text(*read_text_file(fixture_root() + "/" + folder + "/" + course_file_name)).value;
    REQUIRE(as_written.has_value());
    CHECK(as_written->holes.front() == "test");
    CHECK(course_hole_reference(*as_written, 0) == "holes/test.json");
    CHECK(course_folder_of("world/courses/x/course.json") == std::optional<std::string>("world/courses/x"));
    CHECK(!course_folder_of("world/courses/x/holes/course.json"));
    CHECK(!course_folder_of("world/courses/course.json"));
    CHECK(!course_folder_of("world/courses/x/world.json"));

    const std::string backdrop =
        R"("sky": {"date": "06-21", "utc_offset_hours": 2}, "backdrop": {"sky": "s.bmp", "land": "l.bmp", "haze_color": [1, 1, 1], "haze_amount": 1, "haze_distance": 500})";
    const std::string named =
        R"("id": "ok", "name": "Ok", "world": "w.json", "green_stimp_feet": 10, "rules": {"scored": true, "drops": false, "shot_xp": true, "stations": false, "balls_out": 1}, "air": {"elevation_meters": 30, "mean_temperature_c": 15, "daily_temperature_range_c": 8}, )";
    const std::optional<course_definition> parsed = parse_course_from_text("{" + named + backdrop + R"(, "holes": ["ok"]})").value;
    REQUIRE(parsed.has_value());
    CHECK(parsed->air.elevation_meters == 30.0f);
    CHECK(parsed->air.daily_temperature_range_c == 8.0f);
    // The air over it is not guessed.
    CHECK(!parse_course_from_text(R"({"id": "ok", "name": "Ok", "world": "w.json", )" + backdrop + R"(, "holes": ["ok"]})").value);
    CHECK(!parse_course_from_text(R"({"id": "ok", "name": "Ok", "world": "w.json", "green_stimp_feet": 10, "air": {"elevation_meters": 30, "mean_temperature_c": 15, "daily_temperature_range_c": 8}, )" + backdrop + R"(, "holes": ["ok"]})").value);
    CHECK(parsed->rules.scored); CHECK(!parsed->rules.drops); CHECK(parsed->rules.shot_xp); CHECK(!parsed->rules.stations); CHECK(parsed->rules.balls_out == 1);
    // The balls a player may have out is required, and at least the one in play.
    const std::string rules = R"("stations": false, "balls_out": 1})";
    for (const char* replacement : {R"("stations": false})", R"("stations": false, "balls_out": 0})"}) {
        std::string changed = named;
        changed.replace(changed.find(rules), rules.size(), replacement);
        CHECK(!parse_course_from_text("{" + changed + backdrop + R"(, "holes": ["ok"]})").value);
    }
    CHECK(!parse_course_from_text("{" + named + backdrop + R"(, "holes": []})").value);
    CHECK(parse_course_from_text("{" + named + backdrop + R"(, "holes": ["ok", 3]})").error == "holes[1]: not a hole file");
    CHECK(!parse_course_from_text(R"({"name": "Ok", "world": "w.json", )" + backdrop + R"(, "holes": ["ok"]})").value);
    CHECK(!parse_course_from_text(R"({"id": "ok", "world": "w.json", )" + backdrop + R"(, "holes": ["ok"]})").value);
    CHECK(!parse_course_from_text(R"({"id": "ok", "name": "Ok", )" + backdrop + R"(, "holes": ["ok"]})").value);
    CHECK(parse_course_from_text("{" + named + R"("holes": ["ok"]})").error == "backdrop: missing");
    CHECK(!parse_course_from_text("{" + named + R"("backdrop": "b.bmp", "holes": ["ok"]})").value);
    CHECK(!parse_course_from_text(
        "{" + named + R"("backdrop": {"sky": "s.bmp", "haze_color": [1, 1, 1], "haze_amount": 1, "haze_distance": 500}, "holes": ["ok"]})").value);
    CHECK(!parse_course_from_text(
        "{" + named + R"("backdrop": {"sky": "s.bmp", "land": "l.bmp", "haze_amount": 1, "haze_distance": 500}, "holes": ["ok"]})").value);
    CHECK(!parse_course_from_text(
        "{" + named + R"("backdrop": {"sky": "s.bmp", "land": "l.bmp", "haze_color": [1, 1, 1], "haze_amount": 1, "haze_distance": 0}, "holes": ["ok"]})").value);
}

TEST_CASE("a course's sky is a day of the year and how low its sun may sink") {
    CHECK(fixture_hub_course().sky.month == 6);
    CHECK(fixture_hub_course().sky.day == 21);
    CHECK(fixture_hub_course().sky.utc_offset_hours == 2.0f);
    CHECK(fixture_hub_course().sky.lowest_sun_deg == -90.0f);

    const std::string start =
        R"({"id": "ok", "name": "Ok", "world": "w.json", "green_stimp_feet": 10, "rules": {"scored": true, "drops": false, "shot_xp": true, "stations": false, "balls_out": 1}, "holes": ["ok"], "backdrop": {"sky": "s.bmp", "land": "l.bmp", "haze_color": [1, 1, 1], "haze_amount": 1, "haze_distance": 500}, "air": {"elevation_meters": 0, "mean_temperature_c": 15, "daily_temperature_range_c": 8})";
    const auto sky_of = [&start](const std::string& sky) { return parse_course_from_text(start + sky + "}").value; };
    const std::optional<course_definition> white_nights = sky_of(R"(, "sky": {"date": "06-24", "utc_offset_hours": 1, "lowest_sun_deg": 1.5})");
    REQUIRE(white_nights.has_value());
    CHECK(white_nights->sky.month == 6);
    CHECK(white_nights->sky.day == 24);
    CHECK(white_nights->sky.utc_offset_hours == 1.0f);
    CHECK(white_nights->sky.lowest_sun_deg == 1.5f);
    const std::optional<course_definition> winter = sky_of(R"(, "sky": {"date": "12-31", "utc_offset_hours": -5.5})");
    REQUIRE(winter.has_value());
    CHECK(winter->sky.utc_offset_hours == -5.5f);
    CHECK(winter->sky.lowest_sun_deg == -90.0f);
    CHECK(sky_of(R"(, "sky": {"date": "02-28", "utc_offset_hours": -12, "lowest_sun_deg": -90})").has_value());
    CHECK(sky_of(R"(, "sky": {"date": "01-01", "utc_offset_hours": 14, "lowest_sun_deg": 30})").has_value());

    CHECK(!sky_of(""));
    CHECK(!sky_of(R"(, "sky": {})"));
    CHECK(!sky_of(R"(, "sky": "06-21")"));
    for (const char* bad : {"6-21", "06/21", "13-01", "00-10", "06-31", "02-29", "06-00", "1989-06-21", "0a-21"}) {
        CHECK(!sky_of(std::string(R"(, "sky": {"date": ")") + bad + R"(", "utc_offset_hours": 2})"));
    }
    CHECK(!sky_of(R"(, "sky": {"date": "06-21"})"));
    CHECK(!sky_of(R"(, "sky": {"date": "06-21", "utc_offset_hours": 15})"));
    CHECK(!sky_of(R"(, "sky": {"date": "06-21", "utc_offset_hours": -13})"));
    CHECK(!sky_of(R"(, "sky": {"date": "06-21", "utc_offset_hours": "CEST"})"));
    CHECK(!sky_of(R"(, "sky": {"date": "06-21", "utc_offset_hours": 2, "lowest_sun_deg": 31})"));
    CHECK(!sky_of(R"(, "sky": {"date": "06-21", "utc_offset_hours": 2, "lowest_sun_deg": -91})"));
    CHECK(sky_of(R"(, "sky": {"date": "06-21", "utc_offset_hours": 2})")->sky.clock_shift_hours == 0.0f);
    CHECK(sky_of(R"(, "sky": {"date": "06-21", "utc_offset_hours": 2, "clock_shift_hours": 6.5})")->sky.clock_shift_hours == 6.5f);
    CHECK(!sky_of(R"(, "sky": {"date": "06-21", "utc_offset_hours": 2, "clock_shift_hours": 24})"));
    CHECK(!sky_of(R"(, "sky": {"date": "06-21", "utc_offset_hours": 2, "clock_shift_hours": -1})"));
    CHECK(!sky_of(R"(, "sky": {"date": "06-21", "utc_offset_hours": 2, "lowest_sun_deg": "low"})"));
}

namespace {
// The pixel at `row` (from the bottom) and `column` as RGBA.
std::vector<int> bmp_pixel(const rgba_image& image, const int row, const int column) {
    const std::size_t at = static_cast<std::size_t>((row * image.width + column) * 4);
    return {image.pixels[at], image.pixels[at + 1], image.pixels[at + 2], image.pixels[at + 3]};
}
}

TEST_CASE("bmp images decode bottom row first") {
    // 4 x 2, 24-bit: red, green, blue, white along the bottom; black, grey,
    // yellow, cyan along the top. No alpha: every pixel is opaque.
    const std::optional<rgba_image> image = load_bmp_file(fixture_root() + "/" + fixture_hub_folder + "/sky.bmp");
    REQUIRE(image.has_value());
    CHECK(image->width == 4);
    CHECK(image->height == 2);
    REQUIRE(image->pixels.size() == 32U);
    CHECK((bmp_pixel(*image, 0, 0) == std::vector<int>{255, 0, 0, 255}));
    CHECK((bmp_pixel(*image, 0, 2) == std::vector<int>{0, 0, 255, 255}));
    CHECK((bmp_pixel(*image, 1, 2) == std::vector<int>{255, 255, 0, 255}));
    CHECK((bmp_pixel(*image, 1, 3) == std::vector<int>{0, 255, 255, 255}));

    const std::string bytes = *read_text_file(fixture_root() + "/" + fixture_hub_folder + "/sky.bmp");
    CHECK(!parse_bmp(bytes.substr(0, bytes.size() - 4)));
    CHECK(!parse_bmp("BM not an image at all, just some text long enough to pass the header size"));
    CHECK(!load_bmp_file(fixture_root() + "/" + fixture_hub_folder + "/missing.bmp"));
}

TEST_CASE("bmp images written for screenshots read back the same") {
    rgba_image image;
    image.width = 3;  // rows padded to 12 bytes
    image.height = 2;
    image.pixels = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255,
                    10, 20, 30, 255, 40, 50, 60, 0, 70, 80, 90, 128};
    const std::string bytes = encode_bmp(image);
    CHECK(bytes.size() == 54U + 2U * 12U);
    const std::optional<rgba_image> read = parse_bmp(bytes);
    REQUIRE(read.has_value());
    CHECK(read->width == 3);
    CHECK(read->height == 2);
    CHECK((bmp_pixel(*read, 0, 0) == std::vector<int>{255, 0, 0, 255}));
    CHECK((bmp_pixel(*read, 0, 2) == std::vector<int>{0, 0, 255, 255}));
    // Alpha is dropped: every pixel reads back opaque.
    CHECK((bmp_pixel(*read, 1, 1) == std::vector<int>{40, 50, 60, 255}));
    CHECK((bmp_pixel(*read, 1, 2) == std::vector<int>{70, 80, 90, 255}));
}

TEST_CASE("the picture style needs every field in range, and the shipped one loads") {
    REQUIRE(load_picture_style(asset_root()).has_value());
    CHECK(!load_picture_style(fixture_root()).has_value());
    const json shipped = *parse_json(*read_text_file(asset_root() + "/" + picture_style_path));
    const auto parses = [](const json& value) { return parse_picture_from_text(value.dump()).has_value(); };

    json lines = shipped;
    lines["scene_lines"] = json::array({240, 480});
    const std::optional<picture_style> style = parse_picture_from_text(lines.dump());
    REQUIRE(style.has_value());
    CHECK((style->scene_lines == std::vector<int>{240, 480}));
    CHECK(style->ui_lines == 360);
    // Presets are positive whole numbers, fewest lines first, and there is at least one.
    for (const json bad_lines : {json::array(), json::array({0}), json::array({360.5}), json::array({720, 360}),
                                 json::array({360, 360}), json(360)}) {
        lines["scene_lines"] = bad_lines;
        CHECK(!parses(lines));
    }
    lines = shipped;
    for (const json bad_ui : {json(0), json(360.5), json(-1)}) {
        lines["ui_lines"] = bad_ui;
        CHECK(!parses(lines));
    }
    CHECK(!parse_picture_from_text("not json"));

    // Every field is required, in each section.
    for (const char* section : {"camcorder", "tape", "tv"}) {
        for (const auto& [key, value] : shipped[section].items()) {
            json missing = shipped;
            missing[section].erase(key);
            CHECK(!parses(missing));
        }
    }
    for (const char* wear : {"fresh", "worn"}) {
        for (const auto& [key, value] : shipped["tape"][wear].items()) {
            json missing = shipped;
            missing["tape"][wear].erase(key);
            CHECK(!parses(missing));
        }
    }

    const auto out_of_range = [&](const std::vector<std::string>& path, const json& value) {
        json changed = shipped;
        json* field = &changed;
        for (const std::string& key : path) {
            field = &(*field)[key];
        }
        *field = value;
        return !parses(changed);
    };
    CHECK(out_of_range({"tape", "worn", "saturation"}, -0.1f));
    CHECK(out_of_range({"tape", "fresh", "luma_lines"}, 0));
    CHECK(out_of_range({"tape", "tracking_fade_seconds"}, 0));
    CHECK(out_of_range({"tape", "travel_fade_seconds"}, 0));
    CHECK(out_of_range({"tape", "fresh", "grain"}, 1.5f));
    CHECK(out_of_range({"tape", "worn", "dropouts_per_second"}, -1));
    CHECK(out_of_range({"tv", "scanline_full_factor"}, 1));
    CHECK(out_of_range({"tv", "scanline_full_factor"}, 2.5f));
    CHECK(out_of_range({"tv", "curvature"}, 1));
    CHECK(out_of_range({"tv", "border_color"}, json::array({0.0, 0.0, 1.5})));
    CHECK(out_of_range({"tv", "border_color"}, json::array({0.0, 0.0})));
    CHECK(out_of_range({"camcorder", "iris_max_stops"}, -1));
    CHECK(out_of_range({"camcorder", "iris_seconds"}, 0));
    CHECK(out_of_range({"camcorder", "shoulder"}, 1.5f));
    CHECK(out_of_range({"camcorder", "shadow_tint"}, json::array({0.0, -0.1, 0.0})));
}

TEST_CASE("the camcorder clips, crushes, blooms and smears only past white, and meters within its iris") {
    const camcorder_style camera = load_picture_style(asset_root())->camcorder;
    CHECK(camera.shoulder < 1.0f);
    CHECK(camera.toe > 0.0f);
    CHECK(camera.bloom_threshold > 1.0f);
    CHECK(camera.smear_threshold > camera.bloom_threshold);
    CHECK(camera.iris_min_stops < 0.0f);
    CHECK(camera.iris_max_stops > 0.0f);
    // The tape owns colour loss and grain; the camera only adds gain-up noise.
    CHECK(camera.gain_chroma > camera.gain_grain);
}

TEST_CASE("tape wear runs the look from next to no tape to worn") {
    const picture_style picture = *load_picture_style(asset_root());
    const tape_style& tape = picture.tape;
    CHECK(tape_look_at(tape, 0.0f).grain == tape.fresh.grain);
    CHECK(tape_look_at(tape, 1.0f).dropouts_per_second == tape.worn.dropouts_per_second);
    CHECK(tape_look_at(tape, 2.0f).wobble == tape.worn.wobble);
    CHECK(tape_look_at(tape, -1.0f).saturation == tape.fresh.saturation);
    CHECK(near(tape_look_at(tape, 0.5f).chroma_noise, 0.5f * (tape.fresh.chroma_noise + tape.worn.chroma_noise)));
    // Detail blends by blur width: halfway is the harmonic mean of the lines.
    const float halfway = 2.0f / (1.0f / tape.fresh.luma_lines + 1.0f / tape.worn.luma_lines);
    CHECK(std::abs(tape_look_at(tape, 0.5f).luma_lines - halfway) < 0.01f);
    CHECK(std::abs(tape_look_at(tape, 1.0f).luma_lines - tape.worn.luma_lines) < 0.01f);
    // Fresh is next to nothing: no colour shift or tone change, detail finer
    // than the picture's lines.
    CHECK(tape.fresh.luma_lines > 4.0f * static_cast<float>(picture.ui_lines));
    CHECK(tape.fresh.chroma_delay == 0.0f);
    CHECK(tape.fresh.black_lift == 0.0f);
    CHECK(tape.fresh.saturation == 1.0f);
    CHECK(tape.fresh.head_switch_noise == 0.0f);
    // Worn is VHS: colour coarser than brightness, bleeding right, washed out.
    CHECK(tape.worn.chroma_lines < tape.worn.luma_lines);
    CHECK(tape.worn.chroma_delay > 0.0f);
    CHECK(tape.worn.black_lift > 0.0f);
    CHECK(tape.worn.saturation < 1.0f);
}

TEST_CASE("the picture keeps whole window rows per line, and wider windows get more width") {
    struct expected {
        int window_width, window_height, factor, width, height, crop_x, crop_y;
    };
    for (const expected& e : std::vector<expected>{{1920, 1080, 3, 640, 360, 0, 0},
                                                   {3440, 1440, 4, 860, 360, 0, 0},
                                                   {2560, 1440, 4, 640, 360, 0, 0},
                                                   {3840, 2160, 6, 640, 360, 0, 0},
                                                   {1366, 768, 2, 683, 384, 0, 0},
                                                   {2560, 1080, 3, 854, 360, 1, 0},
                                                   {1001, 1001, 3, 334, 334, 0, 0},
                                                   {1003, 1003, 3, 335, 335, 1, 1},
                                                   {320, 200, 1, 320, 200, 0, 0},
                                                   {0, 0, 1, 1, 1, 0, 0}}) {
        const picture_size size = picture_size_for_window(e.window_width, e.window_height, 360, 360);
        CHECK(size.factor == e.factor);
        CHECK(size.width == e.width);
        CHECK(size.height == e.height);
        CHECK(size.crop_x == e.crop_x);
        CHECK(size.crop_y == e.crop_y);
        // The scene covers the window and overhangs it by less than a scene pixel.
        CHECK(size.width * size.factor >= e.window_width);
        CHECK(size.width * size.factor - std::max(1, e.window_width) < size.factor);
    }
}

TEST_CASE("every scene resolution preset keeps square whole-pixel lines and the UI on whole blocks") {
    const picture_style picture = *load_picture_style(asset_root());
    REQUIRE((picture.scene_lines == std::vector<int>{360, 720}));
    struct expected {
        int window_width, window_height, preset, factor, unit, width, height, ui_width, ui_height;
    };
    for (const expected& e : std::vector<expected>{{3440, 1440, 0, 4, 1, 860, 360, 860, 360},
                                                   {3440, 1440, 1, 2, 2, 1720, 720, 860, 360},
                                                   {1920, 1080, 0, 3, 1, 640, 360, 640, 360},
                                                   {1920, 1080, 1, 2, 1, 960, 540, 960, 540},
                                                   {1280, 720, 0, 2, 1, 640, 360, 640, 360},
                                                   {1280, 720, 1, 1, 2, 1280, 720, 640, 360},
                                                   {3840, 2160, 1, 3, 2, 1280, 720, 640, 360}}) {
        const picture_size size = picture_size_for_window(e.window_width, e.window_height,
                                                          picture.scene_lines[static_cast<std::size_t>(e.preset)], picture.ui_lines);
        CHECK(size.factor == e.factor);
        CHECK(size.unit == e.unit);
        CHECK(size.width == e.width);
        CHECK(size.height == e.height);
        CHECK(size.ui_width == e.ui_width);
        CHECK(size.ui_height == e.ui_height);
        // The scene is whole UI blocks, covers the window and overhangs it by less than one block.
        CHECK(size.width == size.ui_width * size.unit);
        CHECK(size.height == size.ui_height * size.unit);
        CHECK(size.width * size.factor >= e.window_width);
        CHECK(size.width * size.factor - e.window_width < size.factor * size.unit);
        CHECK(size.height * size.factor - e.window_height < size.factor * size.unit);
        CHECK(size.crop_x * 2 <= size.width * size.factor - e.window_width + 1);
    }
    // The presets resolve differently at every window height, and never ask for more than one scene pixel per window pixel.
    for (const int height : {720, 1080, 1200, 1440, 2160}) {
        const auto factor = [&](const int preset) {
            return picture_size_for_window(height * 16 / 9, height, picture.scene_lines[static_cast<std::size_t>(preset)],
                                           picture.ui_lines).factor;
        };
        CHECK(factor(0) > factor(1));
    }
    CHECK(picture_size_for_window(1280, 720, 720, 360).factor == 1);
    // On-screen UI block size stays the standard preset's where the window is a whole multiple of the scene lines.
    for (const int height : {720, 1440, 2160}) {
        const picture_size standard = picture_size_for_window(height * 16 / 9, height, 360, 360);
        const picture_size fine = picture_size_for_window(height * 16 / 9, height, 720, 360);
        CHECK(fine.factor * fine.unit == standard.factor * standard.unit);
    }
}

TEST_CASE("32-bit bmp images with an alpha mask keep their alpha") {
    // 4 x 2, as tooling/art/make_art.py writes the land panoramas: red,
    // green, blue, white along the bottom with alpha 255, 128, 0 and 64.
    const std::optional<rgba_image> image = load_bmp_file(fixture_root() + "/" + fixture_hub_folder + "/land.bmp");
    REQUIRE(image.has_value());
    CHECK(image->width == 4);
    CHECK(image->height == 2);
    CHECK((bmp_pixel(*image, 0, 0) == std::vector<int>{255, 0, 0, 255}));
    CHECK((bmp_pixel(*image, 0, 1) == std::vector<int>{0, 255, 0, 128}));
    CHECK((bmp_pixel(*image, 0, 2) == std::vector<int>{0, 0, 255, 0}));
    CHECK((bmp_pixel(*image, 0, 3) == std::vector<int>{255, 255, 255, 64}));
    CHECK((bmp_pixel(*image, 1, 2) == std::vector<int>{255, 255, 0, 255}));

    // The same pixels without the alpha mask are opaque; other masks are refused.
    std::string bytes = *read_text_file(fixture_root() + "/" + fixture_hub_folder + "/land.bmp");
    constexpr std::size_t alpha_mask = 66;
    constexpr std::size_t red_mask = 54;
    std::string no_alpha = bytes;
    no_alpha.replace(alpha_mask, 4, std::string(4, '\0'));
    const std::optional<rgba_image> opaque = parse_bmp(no_alpha);
    REQUIRE(opaque.has_value());
    CHECK((bmp_pixel(*opaque, 0, 2) == std::vector<int>{0, 0, 255, 255}));
    bytes.replace(red_mask, 4, std::string(4, '\0'));
    CHECK(!parse_bmp(bytes));
}

TEST_CASE("course worlds need exactly one start per hole") {
    const course_definition course = fixture_hub_course();
    const std::optional<course_world_definition> world =
        load_course_world_from_file(course_world_file_path(fixture_root(), course), course);
    REQUIRE(world.has_value());
    REQUIRE(world->hole_starts.size() == 3U);
    for (std::size_t i = 0; i < world->hole_starts.size(); ++i) {
        CHECK(world->hole_starts[i].hole_index == static_cast<int>(i));
    }
    CHECK(world->cart_roads.size() == 1U);
    CHECK(world->collectibles.size() == 3U);
    CHECK(world->collectibles[2].requirement.min_level == 2);

    const course_definition one_hole = course_of({"test"});
    CHECK(!parse_course_world_from_text(
        R"({"hole_starts": [{"hole_index": 4, "position": [0, 0, 0]}]})", one_hole).value);
    CHECK(!parse_course_world_from_text(R"({"hole_starts": []})", one_hole).value);
    const course_definition two_holes = course_of({"test", "test2"});
    CHECK(!parse_course_world_from_text(R"({"hole_starts": [
        {"hole_index": 0, "position": [0, 0, 0]},
        {"hole_index": 0, "position": [9, 0, 0]}]})", two_holes).value);
}

TEST_CASE("course worlds say where they are on Earth") {
    const course_definition course = fixture_hub_course();
    const std::optional<course_world_definition> world =
        load_course_world_from_file(course_world_file_path(fixture_root(), course), course);
    REQUIRE(world.has_value());
    CHECK(near(world->latitude_deg, 56.18f));
    CHECK(near(world->longitude_deg, 10.16f));

    const course_definition one_hole = course_of({"test"});
    const std::string rest = R"("hole_starts": [{"hole_index": 0, "position": [0, 0, 0]}],
        "ground": {"origin": [0, 0], "cell_size": 10, "columns": 2, "rows": 2, "heights_cm": [[0, 0], [0, 0]]})";
    const auto with_projection = [&](const std::string& projection) { return "{" + projection + rest + "}"; };
    const std::optional<course_world_definition> south =
        parse_course_world_from_text(with_projection(R"("projection": {"origin_lat": -33.9, "origin_lon": 18.4},)"), one_hole).value;
    REQUIRE(south.has_value());
    CHECK(near(south->latitude_deg, -33.9f));
    CHECK(near(south->longitude_deg, 18.4f));
    CHECK(!parse_course_world_from_text(with_projection(""), one_hole).value);
    CHECK(!parse_course_world_from_text(with_projection(R"("projection": {"origin_lat": 56.2},)"), one_hole).value);
    CHECK(!parse_course_world_from_text(with_projection(R"("projection": {"origin_lat": 95, "origin_lon": 10},)"), one_hole).value);
}

TEST_CASE("a hole's bank is optional, one number per control point") {
    const std::string start = R"({"tee": [0, 0, 0], "pin": [0, 0, 100], "spline": {"width": 20, "control_points": [[0, 0, 0], [0, 0, 100]])";
    const std::optional<hole_data> level = parse_hole_from_text(start + "}}").value;
    REQUIRE(level.has_value());
    CHECK(level->spline.bank.empty());
    const std::optional<hole_data> banked = parse_hole_from_text(start + R"(, "bank": [0.05, -0.02]}})").value;
    REQUIRE(banked.has_value());
    REQUIRE(banked->spline.bank.size() == 2U);
    CHECK(near(banked->spline.bank[1], -0.02f));
    CHECK(!parse_hole_from_text(start + R"(, "bank": [0.05]}})").value);
    CHECK(!parse_hole_from_text(start + R"(, "bank": [0.05, 1e100]}})").value);
}

TEST_CASE("course worlds need a complete ground grid") {
    const course_definition course = fixture_hub_course();
    const std::optional<course_world_definition> world =
        load_course_world_from_file(course_world_file_path(fixture_root(), course), course);
    REQUIRE(world.has_value());
    CHECK(world->ground.columns * world->ground.rows == static_cast<int>(world->ground.heights.size()));

    const course_definition one_hole = course_of({"test"});
    const std::string start = R"("projection": {"origin_lat": 56.2, "origin_lon": 10.2},
        "hole_starts": [{"hole_index": 0, "position": [0, 0, 0]}])";
    const auto with_ground = [&](const std::string& ground) { return "{" + start + ground + "}"; };
    const std::optional<course_world_definition> parsed = parse_course_world_from_text(
        with_ground(R"(, "ground": {"origin": [5, 7], "cell_size": 10, "columns": 2, "rows": 2, "heights_cm": [[0, 100], [200, 100]]})"), one_hole).value;
    REQUIRE(parsed.has_value());
    CHECK(near(sample_height_grid(parsed->ground, 10.0f, 12.0f), 1.5f));
    CHECK(!parse_course_world_from_text(with_ground(""), one_hole).value);
    CHECK(!parse_course_world_from_text(
        with_ground(R"(, "ground": {"origin": [0, 0], "cell_size": 10, "columns": 2, "rows": 2, "heights_cm": [[0, 100], [200]]})"), one_hole).value);

    // Land below zero and steps down are ordinary; numbers no float or sum can hold are refused.
    const auto grid = [&](const std::string& origin, const std::string& columns, const std::string& heights) {
        return parse_course_world_from_text(with_ground(R"(, "ground": {"origin": )" + origin + R"(, "cell_size": 10, "columns": )" +
                                                        columns + R"(, "rows": 2, "heights_cm": )" + heights + "}"),
                                            one_hole).value;
    };
    const std::optional<course_world_definition> below = grid("[0, 0]", "2", "[[-500, -250], [100, -300]]");
    REQUIRE(below.has_value());
    REQUIRE(below->ground.heights.size() == 4U);
    CHECK(near(below->ground.heights[1], -7.5f));
    CHECK(near(below->ground.heights[3], -2.0f));
    CHECK(!grid("[1e100, 0]", "2", "[[0, 0], [0, 0]]"));
    CHECK(!parse_course_world_from_text(
        with_ground(R"(, "ground": {"origin": [0, 1e38], "cell_size": 3e38, "columns": 2, "rows": 2, "heights_cm": [[0, 0], [0, 0]]})"), one_hole).value);
    CHECK(!grid("[0, 0]", "2", "[[0, 1e100], [0, 0]]"));
    CHECK(!grid("[0, 0]", "2", "[[0, 18446744073709551615], [0, 0]]"));
    CHECK(!grid("[0, 0]", "2", "[[9223372036854775807, 9223372036854775807], [0, 0]]"));
    CHECK(!grid("[0, 0]", "2", "[[16777216, 1], [0, 0]]"));
    CHECK(grid("[0, 0]", "2", "[[16777216, -1], [-16777216, 0]]").has_value());
    // A column count the rows do not have is refused before anything is allocated for it.
    CHECK(!grid("[0, 0]", "2147483647", "[[0, 0], [0, 0]]"));
}

TEST_CASE("course worlds default what they omit and refuse a malformed tree, road or zone, naming it") {
    const course_definition one_hole = course_of({"test"});
    const std::string start = R"({"projection": {"origin_lat": 56.2, "origin_lon": 10.2},
        "hole_starts": [{"hole_index": 0, "position": [0, 0, 0]}],
        "ground": {"origin": [0, 0], "cell_size": 10, "columns": 2, "rows": 2, "heights_cm": [[0, 0], [0, 0]]})";
    const parsed<course_world_definition> bare = parse_course_world_from_text(start + "}", one_hole);
    REQUIRE(bare.value.has_value());
    CHECK(bare.value->trees.empty());
    CHECK(bare.value->zones.empty());
    CHECK(bare.value->cart_roads.empty());
    CHECK(bare.value->fences.empty());
    CHECK(bare.value->collectibles.empty());
    CHECK(near(bare.value->hole_starts[0].interaction_radius, default_hole_start_radius));
    const std::optional<course_world_definition> road =
        parse_course_world_from_text(start + R"(, "cart_roads": [{"polyline": [[0, 0, 0], [5, 0, 0]]}]})", one_hole).value;
    REQUIRE(road.has_value());
    REQUIRE(road->cart_roads.size() == 1U);
    CHECK(near(road->cart_roads[0].width, default_cart_road_width));

    const auto refused = [&](const std::string& rest, const std::string& where) {
        const parsed<course_world_definition> world = parse_course_world_from_text(start + rest + "}", one_hole);
        return !world.value && world.error.rfind(where + ":", 0) == 0;
    };
    CHECK(refused(R"(, "cart_roads": [{"polyline": [[0, 0, 0], [5, 0, 0]]}, {"polyline": [[0, 0, 0]]}])", "cart_roads[1].polyline"));
    CHECK(refused(R"(, "cart_roads": [{"polyline": [[0, 0, 0], [5, 0, "x"]]}])", "cart_roads[0].polyline"));
    CHECK(refused(R"(, "cart_roads": [{"polyline": [[0, 0, 0], [5, 0, 0]], "width": -3}])", "cart_roads[0].width"));
    CHECK(refused(R"(, "trees": [{"position": [0, 0]}])", "trees[0].position"));
    CHECK(refused(R"(, "trees": [{"position": [0, 0, 0], "trunk_radius": -1}])", "trees[0].trunk_radius"));
    CHECK(refused(R"(, "material_zones": [{"type": "rough", "outline": [[0, 0], [9, 0], [9, 9]]}])", "material_zones[0].type"));
    CHECK(refused(R"(, "collectibles": [{"position": [0, 0, 0]}])", "collectibles[0].id"));
    CHECK(refused(R"(, "collectibles": [{"id": "x", "position": [0, 0, 0], "reward": {"skill_xp": {"fitness": 0}}}])",
                  "collectibles[0].reward.skill_xp.fitness"));
    CHECK(refused(R"(, "fences": [{"poles": [[0, 0, 0], [5, 0, 0]], "height": 0}])", "fences[0].height"));
    const parsed<course_world_definition> radius = parse_course_world_from_text(R"({"projection": {"origin_lat": 56.2, "origin_lon": 10.2},
        "hole_starts": [{"hole_index": 0, "position": [0, 0, 0], "interaction_radius": "wide"}],
        "ground": {"origin": [0, 0], "cell_size": 10, "columns": 2, "rows": 2, "heights_cm": [[0, 0], [0, 0]]}})", one_hole);
    CHECK(!radius.value);
    CHECK(radius.error.rfind("hole_starts[0].interaction_radius:", 0) == 0);
}

TEST_CASE("every shipped course, hole, world and image loads") {
    const game_content& content = shipped_content();
    // A course file the loader refuses would drop out of the menus silently.
    std::size_t course_folders = 0;
    std::error_code error;
    for (std::filesystem::directory_iterator it(std::filesystem::path(content.asset_root) / courses_path, error);
         !error && it != std::filesystem::directory_iterator(); it.increment(error)) {
        std::error_code type_error;
        course_folders += it->is_directory(type_error) ? 1U : 0U;
    }
    CHECK(content.courses.size() == course_folders);
    const std::optional<rgba_image> grass = load_bmp_file(std::filesystem::path(content.asset_root) / "world" / "ground" / "rough_grass.bmp");
    CHECK(grass.has_value());
    CHECK(load_bmp_file(std::filesystem::path(content.asset_root) / "world" / "ground" / "cart_path.bmp").has_value());
    for (const course_definition& course : content.courses) {
        // The land panorama shows the sky above it and the far ground (never
        // fully hazed) along its bottom.
        const std::optional<rgba_image> sky = load_bmp_file(std::filesystem::path(content.asset_root) / course.backdrop.sky);
        const std::optional<rgba_image> land = load_bmp_file(std::filesystem::path(content.asset_root) / course.backdrop.land);
        REQUIRE(sky.has_value());
        REQUIRE(land.has_value());
        CHECK(land->width == sky->width);
        CHECK(land->height == sky->height);
        CHECK(bmp_pixel(*land, land->height - 1, 0)[3] == 0);
        CHECK(bmp_pixel(*land, 0, 0)[3] > 0);
        CHECK(bmp_pixel(*land, 0, 0)[3] < 255);
        for (std::size_t i = 0; i < course.holes.size(); ++i) {
            CHECK(load_hole_from_file(course_hole_path(content.asset_root, course, i)).has_value());
        }
        if (!course.world.empty()) {
            CHECK(load_course_world_from_file(course_world_file_path(content.asset_root, course), course).has_value());
        }
    }
}

TEST_CASE("json helpers never throw on wrong types") {
    const std::optional<json> value = parse_json(R"({"n": "x", "v": [1, "a", 3], "o": 5})");
    REQUIRE(value.has_value());
    CHECK(!json_float(*value, "n"));
    CHECK(!json_vec3(*value, "v"));
    CHECK(json_object(*value, "o") == nullptr);
    CHECK(json_string_array(*value, "v") == std::vector<std::string>{"a"});
    CHECK(!json_string(json(5), "n"));
    CHECK(json_files_in_directory(fixture_root() + "/missing").empty());
}

TEST_CASE("json numeric helpers refuse overflow instead of wrapping or producing infinity") {
    const auto value = parse_json(R"({
        "int_min": -2147483648, "int_max": 2147483647,
        "below_int": -2147483649, "above_int": 2147483648,
        "uint_max": 4294967295, "above_uint": 4294967296,
        "largest": 18446744073709551615, "negative": -1,
        "huge": 1e100, "tiny": -1e100,
        "v2": [1, 1e100], "v3": [1, -1e100, 3],
        "position": [1, 2, 3], "ordinary": 1.25,
        "wide_integer": 9223372586610589697
    })");
    REQUIRE(value);
    CHECK(json_int(*value, "int_min") == std::numeric_limits<int>::min());
    CHECK(json_int(*value, "int_max") == std::numeric_limits<int>::max());
    for (const char* key : {"below_int", "above_int", "largest"}) {
        CHECK(!json_int(*value, key));
    }
    CHECK(json_uint32(*value, "uint_max") == std::numeric_limits<std::uint32_t>::max());
    for (const char* key : {"negative", "above_uint", "largest"}) {
        CHECK(!json_uint32(*value, key));
    }
    CHECK(json_uint32(json{{"signed", 1}}, "signed") == 1U);
    CHECK(!json_float(*value, "huge"));
    CHECK(!json_float(*value, "tiny"));
    CHECK(!json_vec2(*value, "v2"));
    CHECK(!json_vec3(*value, "v3"));
    CHECK(!json_vec3_array(json::array({(*value)["position"], (*value)["v3"]})));
    CHECK(json_float(*value, "ordinary") == 1.25f);
    CHECK(json_float(*value, "wide_integer") == 9223373136366403584.0f);
    REQUIRE(json_vec3(*value, "position"));
    CHECK(*json_vec3(*value, "position") == glm::vec3(1, 2, 3));
}

namespace {
// The UI grid (renderer/picture_size.h) for 4:3, 16:9 and 21:9 windows at
// every shipped scene resolution; 4:3 is the narrowest the screens are laid out for.
std::vector<overlay_grid> shipped_grids() {
    const picture_style picture = *load_picture_style(asset_root());
    std::vector<overlay_grid> grids;
    for (const int lines : picture.scene_lines) {
        for (const auto& [width, height] : std::vector<std::pair<int, int>>{{1440, 1080}, {1920, 1080}, {2560, 1080}}) {
            const picture_size size = picture_size_for_window(width, height, lines, picture.ui_lines);
            grids.push_back(overlay_grid{size.ui_width, size.ui_height});
        }
    }
    return grids;
}

// A scorecard for `course` with every hole played over par by `players` of
// the longest names, so every cell has its widest text.
scorecard_data played_scorecard(const course_definition& course, const text_assets& text, const int players) {
    scorecard_data scorecard;
    scorecard.course_name = course.name;
    for (const std::string& file : course.holes) {
        const std::optional<hole_data> hole = load_hole_from_file(asset_root() + "/" + file);
        CHECK(hole.has_value());
        scorecard.pars.push_back(hole ? hole->par : 0);
    }
    std::vector<int> strokes;
    for (const int par : scorecard.pars) {
        strokes.push_back(par + 10);
    }
    const std::string name(static_cast<std::size_t>(shipped_content().tuning.server.name_max_length), 'W');
    for (int i = 0; i < players; ++i) {
        scorecard.players.push_back(make_scorecard_player(text.strings, name, strokes, scorecard.pars));
        scorecard.players.back().me = players > 1 && i == 0;
    }
    scorecard.finished = true;
    return scorecard;
}

// The longest course name, which the online menus and HUD show.
std::string longest_course_name() {
    std::string longest;
    for (const course_definition& course : shipped_content().courses) {
        if (course.name.size() > longest.size()) {
            longest = course.name;
        }
    }
    return longest;
}

// Every string the online screens show in their message line: server
// errors, link results and the menus' own.
std::vector<std::string> online_messages(const text_assets& text) {
    std::vector<std::string> messages;
    for (const auto& [key, value] : text.strings.entries) {
        if (key.rfind("online.error.", 0) == 0 || key.rfind("online.link.", 0) == 0 || key == text_online_room_lost) {
            messages.push_back(key);
        }
    }
    return messages;
}

// Signed in with the longest name, a link code and a few minutes on it.
online_menu_status busy_online(const std::size_t name_length) {
    online_menu_status online;
    online.available = true;
    online.status = net_status::connected;
    online.account_id = 7;
    online.name = std::string(name_length, 'W');
    online.link_code = std::string(static_cast<std::size_t>(link_code_length), 'W');
    online.link_code_minutes_left = 99;
    return online;
}

// Every online status the sign-in screen tells apart.
std::vector<online_menu_status> login_statuses() {
    std::vector<online_menu_status> statuses(7);
    statuses[1].available = true;
    statuses[2].available = true;
    statuses[2].status = net_status::failed;
    statuses[2].failure_id = "sign_in_timed_out";
    statuses[3].available = true;
    statuses[3].status = net_status::waiting_for_browser;
    statuses[4].available = true;
    statuses[4].status = net_status::signing_in;
    statuses[5].available = true;
    statuses[5].status = net_status::connecting;
    statuses[6].available = true;
    statuses[6].status = net_status::failed;
    statuses[6].failure_id = net_failure_content_mismatch;
    return statuses;
}

void check_fits(const overlay_grid& grid,
                const text_assets& text,
                const startup_flow_state& state,
                const startup_catalog& catalog,
                const online_menu_status& online) {
    overlay_batch batch;
    batch.grid = grid;
    draw_startup_menu(batch, text, make_startup_menu_render_data(state, catalog, text, online), test_scene_colors().ground);
    CHECK(batch.truncated_text_count == 0U);
}

const club_definition& longest_named_club() {
    const std::vector<club_definition>& clubs = shipped_content().clubs;
    const text_assets& text = shipped_text_assets();
    return *std::max_element(clubs.begin(), clubs.end(), [&text](const club_definition& a, const club_definition& b) {
        return lookup_text(text, a.name.c_str()).size() < lookup_text(text, b.name.c_str()).size();
    });
}

// Every in-round HUD element at once, with the widest values the game shows.
render_data busy_hud(const text_assets& text, const club_definition& club) {
    render_data data;
    data.mode_label = format_text(text, text_hud_mode_online,
                                  {{"course", longest_course_name()},
                                   {"room", "99999"},
                                   {"players", "400"}});
    data.show_swing_clock = true;
    data.swing_backswing = 1.0f;
    data.key_hints = text_hud_address_hints;
    data.setup_word = format_text(text, text_hud_setup_word_pair,
                                  {{"height", lookup_text(text, text_hud_setup_word_punch)},
                                   {"curve", lookup_text(text, text_hud_setup_word_flop)}});
    data.swing_backswing_max = 1.1f;
    data.bag_shown = bag_pictogram::ground;
    data.selected_club_label = club.label;
    data.selected_club_name = lookup_text(text, club.name.c_str());
    data.xp_drops.push_back(render_xp_drop{*find_pixel_icon(shipped_content().icons, "golf_swing"), 99999, 0.5f});
    const shot_number_tuning& numbers = shipped_content().tuning.shot_numbers;
    data.shot_number = render_shot_number{glm::vec3(0.0f), "999", true, numbers.long_half_height * numbers.crit_size * numbers.start_size, numbers.fall, 1.0f};
    data.show_rangefinder = true;
    data.rangefinder_distance_label = format_text(text, text_hud_rangefinder, {{"meters", "999"}});
    data.rangefinder_flag = glm::vec3(0.0f);
    data.rangefinder_lock_lit = true;
    data.rangefinder_height_label =
        format_text(text, text_hud_rangefinder_height, {{"sign", lookup_text(text, text_hud_rangefinder_downhill)}, {"meters", "99"}});
    data.rangefinder_plays_like_label = format_text(text, text_hud_rangefinder_plays_like, {{"meters", "999"}});
    data.rangefinder_wind_label = format_text(text, text_hud_rangefinder_wind, {{"speed", "19.5"}});
    data.rangefinder_wind_angle = 0.0f;

    // Online: a full group of the longest names, over par everywhere, and
    // their name tags.
    const std::size_t longest_name = static_cast<std::size_t>(shipped_content().tuning.server.name_max_length);
    const std::array<player_relationship, 2> relationships{player_relationship::unknown, player_relationship::grouped};
    data.show_scorecard = true;
    data.scorecard = played_scorecard(shipped_content().courses.front(), text, shipped_content().tuning.server.group_capacity);
    for (int i = 0; i < shipped_content().tuning.server.group_capacity; ++i) {
        const std::string name(longest_name, 'W');
        data.name_tags.push_back(render_name_tag{glm::vec3(0.0f), name, relationships[static_cast<std::size_t>(i) % relationships.size()], {}});
    }
    return data;
}
}

TEST_CASE("every shipped course's scorecard shows every hole, its par and the totals, for one player and a full group") {
    const text_assets& text = shipped_text_assets();
    for (const course_definition& course : shipped_content().courses) {
        for (const int players : {1, shipped_content().tuning.server.group_capacity}) {
            const scorecard_data scorecard = played_scorecard(course, text, players);
            const std::size_t holes = scorecard.pars.size();
            const bool out_and_in = holes > 9U;
            int total_par = 0;
            for (const int par : scorecard.pars) {
                total_par += par;
            }
            for (const bool results : {false, true}) {
                const std::vector<scorecard_label> labels = scorecard_labels(text, scorecard, results);
                std::vector<std::string> hole_numbers;
                std::vector<std::string> pars;
                std::vector<std::string> par_totals;
                std::vector<std::string> headings;
                std::size_t strokes = 0;
                std::size_t stroke_totals = 0;
                std::size_t relatives = 0;
                for (const scorecard_label& label : labels) {
                    switch (label.kind) {
                        case scorecard_label_kind::hole: hole_numbers.push_back(label.text); break;
                        case scorecard_label_kind::par: pars.push_back(label.text); break;
                        case scorecard_label_kind::par_total: par_totals.push_back(label.text); break;
                        case scorecard_label_kind::heading: headings.push_back(label.text); break;
                        case scorecard_label_kind::strokes: strokes += label.text.empty() ? 0U : 1U; break;
                        case scorecard_label_kind::strokes_total:
                            stroke_totals += label.text == std::to_string(scorecard.players.front().total_strokes) ? 1U : 0U;
                            break;
                        case scorecard_label_kind::relative: relatives += label.text == scorecard.players.front().relative_label ? 1U : 0U; break;
                        case scorecard_label_kind::card:
                        case scorecard_label_kind::name: break;
                    }
                }
                REQUIRE(hole_numbers.size() == holes);
                for (std::size_t i = 0; i < holes; ++i) {
                    CHECK(hole_numbers[i] == std::to_string(i + 1U));
                    CHECK(pars[i] == std::to_string(scorecard.pars[i]));
                }
                CHECK(strokes == holes * static_cast<std::size_t>(players));
                CHECK(stroke_totals == static_cast<std::size_t>(players));
                CHECK(relatives == static_cast<std::size_t>(players));
                CHECK(std::find(par_totals.begin(), par_totals.end(), std::to_string(total_par)) != par_totals.end());
                CHECK(std::count(headings.begin(), headings.end(), lookup_text(text, text_scorecard_total)) == 1);
                CHECK(std::count(headings.begin(), headings.end(), lookup_text(text, text_scorecard_out)) == (out_and_in ? 1 : 0));
                CHECK(std::count(headings.begin(), headings.end(), lookup_text(text, text_scorecard_in)) == (out_and_in ? 1 : 0));
                CHECK(par_totals.size() == (out_and_in ? 3U : 1U));

                // Every label in its own box on the screen, legible at every aspect.
                for (std::size_t i = 0; i < labels.size(); ++i) {
                    const ui_rect& box = labels[i].box;
                    CHECK(rect_left(box) >= -1.0f);
                    CHECK(rect_right(box) <= 1.0f);
                    CHECK(rect_bottom(box) >= -1.0f);
                    CHECK(rect_top(box) <= 1.0f);
                    for (std::size_t j = i + 1U; j < labels.size(); ++j) {
                        const ui_rect& other = labels[j].box;
                        const float overlap_x = std::min(rect_right(box), rect_right(other)) - std::max(rect_left(box), rect_left(other));
                        const float overlap_y = std::min(rect_top(box), rect_top(other)) - std::max(rect_bottom(box), rect_bottom(other));
                        CHECK((overlap_x <= 1e-4f || overlap_y <= 1e-4f));
                    }
                    for (const overlay_grid& grid : shipped_grids()) {
                        CHECK((labels[i].text.empty() || fit_text_scale(text.font, labels[i].style, labels[i].text, box, grid) >= 1));
                    }
                }
            }
        }
    }
}

TEST_CASE("the shipped hole sign's board has its face texture's shape") {
    const hole_sign_tuning& sign = shipped_content().tuning.hole_sign;
    CHECK(near(sign.board_width / sign.board_height,
               static_cast<float>(hole_sign_face_width) / static_cast<float>(hole_sign_face_height), 0.001f));
}

TEST_CASE("every shipped course's map numbers each hole in the middle of the hole, legible and clear of the others") {
    const game_content& content = shipped_content();
    const text_assets& text = shipped_text_assets();
    for (const course_definition& course : content.courses) {
        const std::optional<course_world_definition> world =
            load_course_world_from_file(course_world_file_path(content.asset_root, course), course);
        REQUIRE(world.has_value());
        REQUIRE(world->hole_starts.size() == course.holes.size());
        render_data data;
        glm::vec3 low(std::numeric_limits<float>::max());
        glm::vec3 high(std::numeric_limits<float>::lowest());
        for (std::size_t i = 0; i < course.holes.size(); ++i) {
            const std::optional<hole_data> hole = load_hole_from_file(course_hole_path(content.asset_root, course, i));
            REQUIRE(hole.has_value());
            const std::vector<glm::vec3> line = line_of_play(place_hole(*hole, world->hole_starts[i]));
            // The map fits the holes' ribbons (play_area::holes_outline).
            const glm::vec3 reach(std::max(hole->spline.width, hole->spline.rough_width) * 0.5f);
            for (const glm::vec3& point : line) {
                low = glm::min(low, point - reach);
                high = glm::max(high, point + reach);
            }
            // Numbered as their signs are: a practice station by a green has none.
            if (hole->tee_box) {
                data.map_holes.push_back(render_map_hole{std::to_string(i + 1), line, std::nullopt});
            }
        }
        data.course_map_outline = {low, glm::vec3(high.x, 0.0f, low.z), high, glm::vec3(low.x, 0.0f, high.z)};
        data.player_position = data.map_holes.front().line_of_play.front();
        for (const overlay_grid& grid : shipped_grids()) {
            const course_map_layout layout = make_course_map_layout(data, grid);
            const std::vector<ui_rect> boxes = course_map_number_boxes(layout, grid, data);
            REQUIRE(boxes.size() == data.map_holes.size());
            const glm::vec2 pixels(static_cast<float>(grid.width) * 0.5f, static_cast<float>(grid.height) * 0.5f);
            for (std::size_t i = 0; i < boxes.size(); ++i) {
                // On the hole's line of play, in its middle half.
                const std::vector<glm::vec3>& line = data.map_holes[i].line_of_play;
                const float length = polyline_length(line);
                float off_line = std::numeric_limits<float>::max();
                for (int step = 25; step <= 75; ++step) {
                    const glm::vec2 point = map_point(layout, point_along(line, length * static_cast<float>(step) / 100.0f));
                    off_line = std::min(off_line, glm::length((point - boxes[i].center) * pixels));
                }
                CHECK(off_line < 2.0f);
                for (std::size_t j = 0; j < i; ++j) {
                    const glm::vec2 gap = glm::abs(boxes[i].center - boxes[j].center) - (boxes[i].half_size + boxes[j].half_size);
                    CHECK((gap.x >= 0.0f || gap.y >= 0.0f));
                }
            }
            // The numbers, scale bar and north arrow fit.
            overlay_batch batch;
            batch.grid = grid;
            draw_course_map_marks(batch, text, layout, data, test_scene_colors().map);
            CHECK(batch.truncated_text_count == 0U);
        }
    }
}

TEST_CASE("every shipped course's map shows its holes as large as fits, on land to the paper's edges") {
    const game_content& content = shipped_content();
    for (const course_definition& course : content.courses) {
        const std::optional<course_world_definition> world =
            load_course_world_from_file(course_world_file_path(content.asset_root, course), course);
        REQUIRE(world.has_value());
        std::vector<hole_data> holes;
        for (std::size_t i = 0; i < course.holes.size(); ++i) {
            const std::optional<hole_data> hole = load_hole_from_file(course_hole_path(content.asset_root, course, i));
            REQUIRE(hole.has_value());
            holes.push_back(*hole);
        }
        const play_area placed = place_course_holes(holes, *world, content.tuning);
        render_data data;
        data.course_map_outline = course_outline(placed.holes, placed.zones);
        REQUIRE(data.course_map_outline.size() >= 3U);
        data.player_position = world->hole_starts.front().position;
        const height_grid& land = world->ground;
        const glm::vec2 land_low(land.origin_x, land.origin_z);
        const glm::vec2 land_high = land_low + glm::vec2(static_cast<float>(land.columns - 1),
                                                         static_cast<float>(land.rows - 1)) * land.cell_size;
        for (const overlay_grid& grid : shipped_grids()) {
            const course_map_layout layout = make_course_map_layout(data, grid);
            // The holes reach across, or up, most of the paper.
            glm::vec2 low(std::numeric_limits<float>::max());
            glm::vec2 high(std::numeric_limits<float>::lowest());
            for (const glm::vec3& point : data.course_map_outline) {
                low = glm::min(low, map_point(layout, point));
                high = glm::max(high, map_point(layout, point));
            }
            const glm::vec2 fill = (high - low) / (layout.half_size * 2.0f);
            CHECK(std::max(fill.x, fill.y) > 0.8f);
            // Every corner of the ground printed on the paper is on the land.
            for (const glm::vec2 sign : {glm::vec2(-1.0f, -1.0f), glm::vec2(1.0f, -1.0f), glm::vec2(1.0f, 1.0f),
                                         glm::vec2(-1.0f, 1.0f)}) {
                const glm::vec2 paper = sign * (layout.half_size - glm::vec2(course_map_inset)) / layout.scale;
                const glm::vec2 delta(paper.x * layout.turn.x + paper.y * layout.turn.y,
                                      -paper.x * layout.turn.y + paper.y * layout.turn.x);
                const glm::vec3 corner(layout.world_center.x - delta.x, 0.0f, layout.world_center.z + delta.y);
                CHECK(glm::length(map_point(layout, corner) - layout.center -
                                  sign * (layout.half_size - glm::vec2(course_map_inset))) < 0.0001f);
                CHECK(corner.x >= land_low.x);
                CHECK(corner.z >= land_low.y);
                CHECK(corner.x <= land_high.x);
                CHECK(corner.z <= land_high.y);
            }
        }
    }
}

TEST_CASE("every shipped hole sign fits its number, par and a four-digit length") {
    const text_assets& text = shipped_text_assets();
    const play_area area = hole_area(straight_hole(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, 300.0f), 30.0f),
                                           shipped_content().tuning);
    REQUIRE(area.signs.size() == 1U);
    for (const course_definition& course : shipped_content().courses) {
        for (std::size_t i = 0; i < course.holes.size(); ++i) {
            const std::optional<hole_data> hole = load_hole_from_file(course_hole_path(shipped_content().asset_root, course, i));
            REQUIRE(hole.has_value());
            overlay_batch batch;
            draw_hole_sign_face(batch, text, make_hole_sign_labels(text, static_cast<int>(i) + 1, hole->par, 9999, false), area,
                                area.signs.front(), test_scene_colors().map);
            CHECK(batch.truncated_text_count == 0U);
        }
    }
}

TEST_CASE("every shipped hole sign's map frames its hole and shows what lies on it") {
    const game_content& content = shipped_content();
    const text_assets& text = shipped_text_assets();
    const map_inks& inks = test_scene_colors().map;
    // How far past the hole's fairway and rough the frame may reach on either
    // side along its tighter axis (for the pin's green).
    constexpr float slack = 30.0f;
    constexpr int margin = 1;
    for (const course_definition& course : content.courses) {
        const std::optional<course_world_definition> world =
            load_course_world_from_file(course_world_file_path(content.asset_root, course), course);
        REQUIRE(world.has_value());
        std::vector<hole_data> holes;
        for (std::size_t i = 0; i < course.holes.size(); ++i) {
            const std::optional<hole_data> hole = load_hole_from_file(course_hole_path(content.asset_root, course, i));
            REQUIRE(hole.has_value());
            holes.push_back(*hole);
        }
        // What a sign's face is drawn from: the placed holes and their signs.
        play_area area = place_course_holes(holes, *world, content.tuning);
        std::vector<hole_data> placed;
        for (std::size_t i = 0; i < holes.size(); ++i) {
            placed.push_back(place_hole(holes[i], world->hole_starts[i]));
        }
        area.signs = place_hole_signs(area, placed, content.tuning.hole_sign, content.tuning.cart_path.clearance);
        REQUIRE(area.signs.size() ==
                static_cast<std::size_t>(std::count_if(holes.begin(), holes.end(), [](const hole_data& hole) { return hole.tee_box; })));
        for (const hole_sign& sign : area.signs) {
            // The pin is on the hole's own ground, and so is its line of play.
            for (const glm::vec3& point : {point_along(sign.line_of_play, sign.length * 0.5f), sign.line_of_play.back()}) {
                const std::optional<hole_sign_map_spot> spot = hole_sign_map_spot_at(area, sign, point);
                CHECK((spot.has_value() && spot->own_hole));
            }
            const hole_sign_map_frame frame = make_hole_sign_map_frame(area, sign);
            const auto in_box = [](const glm::ivec2 texel, const int inset) {
                return texel.x >= inset && texel.y >= inset && texel.x < hole_sign_map_width - inset &&
                       texel.y < hole_sign_map_height - inset;
            };
            // The whole line of play, with its fairway and rough, on the map.
            glm::vec2 low(std::numeric_limits<float>::max());
            glm::vec2 high(std::numeric_limits<float>::lowest());
            std::vector<glm::vec3> samples;
            for (float along = 0.0f; along < sign.length; along += 2.0f) {
                samples.push_back(point_along(sign.line_of_play, along));
            }
            samples.push_back(sign.line_of_play.back());
            for (const glm::vec3& point : samples) {
                CHECK(in_box(frame.texel(point), margin));
                for (const float side : {-1.0f, 1.0f}) {
                    CHECK(in_box(frame.texel(point + frame.far_side * (side * sign.half_width * 0.9f)), 0));
                    for (const glm::vec3& axis : {frame.to_pin, frame.far_side}) {
                        const glm::vec3 offset = horizontal(point + axis * (side * sign.half_width) - frame.origin);
                        const glm::vec2 local(glm::dot(offset, frame.to_pin), glm::dot(offset, frame.far_side));
                        low = glm::min(low, local);
                        high = glm::max(high, local);
                    }
                }
            }
            // Nothing far off the hole stretches it: along one of its axes the
            // box, less its margin, is the hole's own corridor and a little more.
            const glm::vec2 box(static_cast<float>(hole_sign_map_width), static_cast<float>(hole_sign_map_height));
            const glm::vec2 seen = (box - glm::vec2(4.0f)) / frame.texels_per_unit;
            const glm::vec2 corridor = high - low + glm::vec2(2.0f * slack);
            CHECK((seen.x <= corridor.x || seen.y <= corridor.y));

            // Every green, bunker and pond on the hole's corridor is on the map
            // in its own ink, whichever hole it was mapped with.
            overlay_batch batch;
            draw_hole_sign_face(batch, text, make_hole_sign_labels(text, 1, 3, 100, false), area, sign, inks);
            const rgba_image face = rasterize_overlay_batch(batch, test_props().at("hole_sign").color("board"));
            const auto drawn = [&](const glm::vec3& ink) {
                for (std::size_t i = 0; i + 3 < face.pixels.size(); i += 4) {
                    if (face.pixels[i] == std::lround(ink.r * 255.0f) && face.pixels[i + 1] == std::lround(ink.g * 255.0f) &&
                        face.pixels[i + 2] == std::lround(ink.b * 255.0f)) {
                        return true;
                    }
                }
                return false;
            };
            for (const material_zone& zone : area.zones) {
                // A point surely in the zone: the middle of its biggest triangle.
                glm::vec3 inside(0.0f);
                float biggest = -1.0f;
                for (const auto& [a, b, c] : zone_triangles(zone)) {
                    const float size = std::abs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
                    if (size > biggest) {
                        biggest = size;
                        inside = glm::vec3((a.x + b.x + c.x) / 3.0f, 0.0f, (a.y + b.y + c.y) / 3.0f);
                    }
                }
                float off_line = std::numeric_limits<float>::max();
                for (const glm::vec3& point : samples) {
                    off_line = std::min(off_line, horizontal_distance(point, inside));
                }
                if (off_line > sign.half_width) {
                    continue;
                }
                CHECK(in_box(frame.texel(inside), 0));
                const std::optional<terrain_material> there = zone_material_at(area.zones, inside);
                const std::optional<hole_sign_map_spot> spot = hole_sign_map_spot_at(area, sign, inside);
                REQUIRE(there.has_value());
                REQUIRE(spot.has_value());
                CHECK(spot->material == *there);
                CHECK(drawn(hole_sign_map_ink(inks, *spot)));
            }
        }
    }
}

TEST_CASE("every shipped screen fits its text without cutting any off") {
    const text_assets& text = shipped_text_assets();
    const startup_catalog catalog = *load_startup_catalog(shipped_content(), text).catalog;
    const online_menu_status online = busy_online(catalog.name_max_length);
    for (const overlay_grid& grid : shipped_grids()) {
        for (const startup_flow flow : {startup_flow::main, startup_flow::help, startup_flow::tour_picker, startup_flow::exit_prompt,
                                        startup_flow::natural_shape_picker,
                                        startup_flow::link_code_show}) {
            startup_flow_state state;
            state.flow = flow;
            check_fits(grid, text, state, catalog, online_menu_status{});
            check_fits(grid, text, state, catalog, online);
        }
        for (const online_menu_status& status : login_statuses()) {
            startup_flow_state state;
            open_online_login(state);
            check_fits(grid, text, state, catalog, status);
        }

        // A full field, and every message the server or the menus can show.
        for (const startup_flow flow : {startup_flow::main, startup_flow::name_entry, startup_flow::link_code_entry,
                                        startup_flow::link_code_show,
                                        startup_flow::joining}) {
            for (const std::string& message : online_messages(text)) {
                startup_flow_state state;
                state.flow = flow;
                state.message_key = message;
                state.field.max_length = catalog.name_max_length;
                state.field.value = std::string(catalog.name_max_length, 'W');
                state.joining_course.name = longest_course_name();
                online_menu_status status = online;
                if (flow == startup_flow::link_code_show) {
                    status.link_code.clear();
                }
                check_fits(grid, text, state, catalog, status);
            }
        }

        // The in-round menu, with and without a hole to give up (the
        // longest number a course has).
        for (const std::optional<std::size_t> give_up : {std::optional<std::size_t>{}, std::optional<std::size_t>{17}}) {
            startup_flow_state confirm;
            open_confirm_menu(confirm, give_up);
            overlay_batch confirm_batch;
            confirm_batch.grid = grid;
            draw_startup_menu(confirm_batch, text, make_confirm_menu_render_data(confirm, text, catalog.settings),
                              test_scene_colors().ground);
            CHECK(confirm_batch.truncated_text_count == 0U);
        }

        // Settings from the main menu and in a round, at every setting's
        // widest values.
        for (const bool lowest : {true, false}) {
            startup_flow_state settings;
            settings.flow = startup_flow::settings;
            for (const setting_definition& definition : catalog.settings) {
                settings.settings[definition.id] = lowest ? definition.min : definition.max;
            }
            check_fits(grid, text, settings, catalog, online);
            open_confirm_menu(settings);
            settings.confirm_settings = true;
            overlay_batch settings_batch;
            settings_batch.grid = grid;
            draw_startup_menu(settings_batch, text, make_confirm_menu_render_data(settings, text, catalog.settings),
                              test_scene_colors().ground);
            CHECK(settings_batch.truncated_text_count == 0U);
        }

        // Every page of the fullest book, at its widest.
        const game_state full = busy_book_game();
        const book_contents book = make_book(full, book_sources{text, shipped_content().skills, full.course_names});
        for (int spread = 0; spread * 2 < static_cast<int>(book.pages.size()); ++spread) {
            overlay_batch book_batch;
            book_batch.grid = grid;
            draw_book(book_batch, text, *book_render(book_view{true, spread, 1.0f}, book, std::nullopt));
            CHECK(book_batch.truncated_text_count == 0U);
        }

        for (const club_definition& club : shipped_content().clubs) {
            overlay_batch batch;
            batch.grid = grid;
            draw_hud(batch, text, busy_hud(text, club), glm::mat4(1.0f));
            CHECK(batch.truncated_text_count == 0U);
        }

        // The give-up question at a tee.
        {
            render_data data = busy_hud(text, longest_named_club());
            data.give_up_label = format_text(text, text_hud_give_up, {{"hole", "18"}});
            overlay_batch batch;
            batch.grid = grid;
            draw_hud(batch, text, data, glm::mat4(1.0f));
            CHECK(batch.truncated_text_count == 0U);
        }

        // The swing's keys, its meter partway up.
        {
            render_data data = busy_hud(text, longest_named_club());
            data.key_hints = text_hud_address_hints;
            data.swing_meter = 0.4f;
            overlay_batch batch;
            batch.grid = grid;
            draw_hud(batch, text, data, glm::mat4(1.0f));
            CHECK(batch.truncated_text_count == 0U);
        }

        // At my bag, its keys; its picker open on every club, and my bag on my back.
        {
            render_data data = busy_hud(text, longest_named_club());
            data.key_hints = nullptr;
            data.show_bag_hints = true;
            overlay_batch batch;
            batch.grid = grid;
            draw_hud(batch, text, data, glm::mat4(1.0f));
            CHECK(batch.truncated_text_count == 0U);
            render_club_picker picker;
            for (const club_definition& each : shipped_content().clubs) {
                picker.labels.push_back(each.label);
            }
            for (std::size_t highlighted = 0; highlighted < picker.labels.size(); ++highlighted) {
                picker.highlighted = highlighted;
                picker.in_hand = picker.labels.size() - 1 - highlighted;
                data.club_picker = picker;
                overlay_batch with_picker;
                with_picker.grid = grid;
                draw_hud(with_picker, text, data, glm::mat4(1.0f));
                CHECK(with_picker.truncated_text_count == 0U);
            }
        }

        // Every refusal the server can send as an error notice; waiting, progress and
        // penalties as a status notice.
        std::vector<std::string> refusals = online_messages(text);
        refusals.push_back(text_hud_bag_on_back);
        refusals.push_back(text_hud_seat_taken);
        refusals.push_back(text_hud_bag_spot_taken);
        const std::vector<std::string> statuses{text_scorecard_waiting_for_group, text_hub_pending, text_hud_water_penalty, text_hud_ball_hit_penalty};
        for (const message_severity severity : {message_severity::error, message_severity::status}) {
            for (const std::string& message : severity == message_severity::error ? refusals : statuses) {
                render_data data = busy_hud(text, longest_named_club());
                data.notice_label = lookup_text(text, message.c_str());
                data.notice_severity = severity;
                overlay_batch batch;
                batch.grid = grid;
                draw_hud(batch, text, data, glm::mat4(1.0f));
                CHECK(batch.truncated_text_count == 0U);
            }
        }

        for (const course_definition& course : shipped_content().courses) {
            for (const int players : {1, shipped_content().tuning.server.group_capacity}) {
                scorecard_data scorecard = played_scorecard(course, text, players);
                scorecard.next_round = players > 1;
                overlay_batch compact;
                compact.grid = grid;
                draw_compact_scorecard(compact, text, scorecard);
                CHECK(compact.truncated_text_count == 0U);

                overlay_batch results;
                results.grid = grid;
                draw_course_results(results, text, scorecard);
                CHECK(results.truncated_text_count == 0U);
            }
        }

        // The datestamp at its widest in every month under OFFLINE, with the HUD; the VCR's tags.
        for (const vcr_tag tag : {vcr_tag::play, vcr_tag::pause}) {
            for (int month = 1; month <= 12; ++month) {
                render_vcr vcr;
                vcr.tag = tag;
                vcr.show_datestamp = true;
                vcr.show_offline = true;
                const double day = static_cast<double>(days_from_civil(1989, month, 28)) + (12.0 + 59.0 / 60.0) / 24.0;
                vcr.datestamp = make_datestamp(text, day, 0.0);
                overlay_batch batch;
                batch.grid = grid;
                draw_hud(batch, text, busy_hud(text, longest_named_club()), glm::mat4(1.0f));
                draw_datestamp(batch, text, vcr);
                draw_vcr_tag(batch, text, vcr);
                CHECK(batch.truncated_text_count == 0U);
            }
        }

        // The god menu with every weather, live and held, offline and online.
        for (std::size_t kind = 0; kind < weather_kind_count; ++kind) {
            for (const bool held : {false, true}) {
                god_menu_state menu;
                menu.open = true;
                if (held) {
                    menu.weather = static_cast<weather_kind>(kind);
                    menu.wind_speed = 20.0f;
                    menu.wind_heading = 0.5f;
                    menu.wetness = 1.0f;
                    menu.cloud = 1.0f;
                    menu.thunder = 1.0f;
                }
                sky_controls sky;
                sky.pinned_hour = held ? std::optional<float>(23.5f) : std::nullopt;
                weather_state shown;
                shown.kind = static_cast<weather_kind>(kind);
                shown.wind = glm::vec3(18.8f, 0.0f, 0.0f);
                shown.wetness = 1.0f;
                overlay_batch batch;
                batch.grid = grid;
                draw_god_menu(batch, text, god_menu_view(menu, sky, shown, 23.5f, !held, text));
                CHECK(batch.truncated_text_count == 0U);
            }
        }

        // The look tuning panel at every palette key, and every notice it gives.
        const lighting_palette palette = *load_lighting(asset_root());
        look_tuning_state tuning;
        tuning.entries = *load_tuning_panel(asset_root(), palette);
        tuning.open = true;
        for (const lighting_key& key : palette.keys) {
            tuning.sun_elevation_deg = key.sun_elevation_deg;
            overlay_batch batch;
            batch.grid = grid;
            draw_god_menu(batch, text, look_tuning_view(tuning, palette, text));
            CHECK(batch.truncated_text_count == 0U);
        }
        for (const char* file : {lighting_path, picture_style_path}) {
            for (const look_problem problem : {look_problem::unreadable, look_problem::not_json, look_problem::not_valid}) {
                tuning.watch.error = look_error{file, problem};
                overlay_batch batch;
                batch.grid = grid;
                draw_notice(batch, text, look_notice(tuning, text), message_severity::error);
                CHECK(batch.truncated_text_count == 0U);
            }
        }
        tuning.watch.error.reset();
        tuning.unwritten = true;
        overlay_batch unwritten;
        unwritten.grid = grid;
        draw_notice(unwritten, text, look_notice(tuning, text), message_severity::error);
        CHECK(unwritten.truncated_text_count == 0U);

        overlay_batch loading;
        loading.grid = grid;
        draw_loading_screen(loading, text);
        CHECK(loading.truncated_text_count == 0U);
    }
}

TEST_CASE("the shipped look tuning panel lists ranged numbers of lighting.json, each labelled in the string table") {
    const std::optional<std::vector<tuning_entry>> entries = load_tuning_panel(asset_root(), *load_lighting(asset_root()));
    REQUIRE(entries.has_value());
    for (const tuning_entry& entry : *entries) {
        CHECK(shipped_text_assets().strings.entries.count(entry.label) == 1U);
    }
}

TEST_CASE("the shipped online config loads, and dev overrides replace only what they set") {
    const std::optional<std::string> text = read_text_file(asset_root() + "/" + online_config_path);
    REQUIRE(text.has_value());
    const std::optional<online_config> config = parse_online_config_from_text(*text);
    REQUIRE(config.has_value());
    CHECK(!config->server_uri.empty());
    CHECK(config->auth_scopes.find("openid") != std::string::npos);
    CHECK(!config->anonymous);

    const online_override_result resolved = with_overrides(*config, "http://localhost:3000", "", true);
    REQUIRE(resolved.config.has_value());
    const online_config& local = *resolved.config;
    CHECK(local.server_uri == "http://localhost:3000");
    CHECK(local.database == config->database);
    CHECK(local.anonymous);
    CHECK(!parse_online_config_from_text("{\"server_uri\": \"x\"}").has_value());
}

TEST_CASE("a server override never gets a sign-in token and needs TLS unless it is this machine") {
    online_config trusted;
    trusted.server_uri = "http://lan-server:3000";
    trusted.database = "golfpp";
    trusted.anonymous = false;

    for (const char* uri : {"https://golf.example.com", "wss://golf.example.com:443/x", "HTTPS://Golf.Example.com",
                            "http://localhost", "http://127.0.0.1:3000", "ws://[::1]:3000", "http://LocalHost:3000/path"}) {
        const online_override_result result = with_overrides(trusted, uri, "", false);
        CHECK(result.config.has_value());
        CHECK(result.config && result.config->anonymous);
        CHECK(result.config && result.config->server_uri == uri);
    }
    for (const char* uri : {"http://192.168.1.5:3000", "ws://lan-server", "http://localhost.example.com", "http://127.0.0.2",
                            "http://[::2]:3000", "ftp://localhost", "localhost:3000", "golf.example.com",
                            "https://user@golf.example.com", "https://user:pw@localhost", "http://user@localhost",
                            "https://", "https://:3000", "https://host:", "https://host:port", "https://[::1", "https://ho st",
                            "https://[::1]x"}) {
        const online_override_result result = with_overrides(trusted, uri, "", true);
        CHECK(!result.config.has_value());
        CHECK(!result.error.empty());
    }

    const online_override_result untouched = with_overrides(trusted, "", "", false);
    REQUIRE(untouched.config.has_value());
    CHECK(untouched.config->server_uri == trusted.server_uri);
    CHECK(!untouched.config->anonymous);

    const online_override_result database_only = with_overrides(trusted, "", "other", false);
    REQUIRE(database_only.config.has_value());
    CHECK(database_only.config->server_uri == trusted.server_uri);
    CHECK(database_only.config->database == "other");
    CHECK(!database_only.config->anonymous);

    // The file's own server stays trusted, even when the override repeats it.
    const online_override_result repeated = with_overrides(trusted, trusted.server_uri, "", false);
    REQUIRE(repeated.config.has_value());
    CHECK(!repeated.config->anonymous);
}

TEST_CASE("every reference fixture names where its numbers come from") {
    // Every object holding a "value" or a "form" says its source, and
    // whether that was checked against the primary text.
    std::function<void(const json&, const std::string&)> walk = [&](const json& node, const std::string& path) {
        if (!node.is_object()) {
            return;
        }
        if (node.contains("value") || node.contains("form")) {
            const bool cited = node.contains("source") || node.contains("note");
            CHECK(cited);
            if (!cited) {
                std::printf("uncited: %s\n", path.c_str());
            }
        }
        for (const auto& [key, child] : node.items()) {
            walk(child, path + "/" + key);
        }
    };
    const std::vector<std::filesystem::path> files = json_files_in_directory(fixture_root() + "/reference");
    REQUIRE(files.size() >= 9U);
    for (const std::filesystem::path& path : files) {
        const std::optional<json> root = parse_json(*read_text_file(path));
        REQUIRE(root.has_value());
        CHECK((root->contains("source") || root->size() > 0U));
        walk(*root, path.filename().string());
    }
    // The tour table has every club TrackMan lists, its numbers in metric.
    const std::optional<json> tour = parse_json(*read_text_file(fixture_root() + "/reference/trackman_tour.json"));
    const json* clubs = json_array(*tour, "clubs");
    REQUIRE(clubs != nullptr);
    CHECK(clubs->size() == 12U);
    CHECK(near(*json_float(clubs->front(), "carry"), 258.0f, 0.001f));
}

TEST_CASE("every shipped pond's water lies on ground under its level") {
    std::vector<std::string> dry;
    for (const course_definition& course : shipped_content().courses) {
        game_state state = make_game_state(shipped_content(), save_data{});
        REQUIRE(start_course(state, course));
        int above = 0;
        for (std::size_t i = 0; i < state.area.zones.size(); ++i) {
            const material_zone& zone = state.area.zones[i];
            if (zone.type != material_zone_type::water) {
                continue;
            }
            for (float x = zone.center.x - zone.half_size.x; x <= zone.center.x + zone.half_size.x; x += 2.0f) {
                for (float z = zone.center.z - zone.half_size.y; z <= zone.center.z + zone.half_size.y; z += 2.0f) {
                    // The ground, not what stands on it (a bridge, a tee box).
                    const glm::vec3 at(x, 0.0f, z);
                    const terrain_sample sample = sample_area(state.area, at);
                    const float ground = sample_terrain_mesh(state.area.ground, at, state.area.ground_y).point.y;
                    // On the outline itself the bank crosses the level along the
                    // ground's straight triangles, a few centimetres off the curve.
                    if (sample.material == terrain_material::water && !(ground < sample.water_level + 0.05f)) {
                        ++above;
                    }
                }
            }
        }
        if (above > 0) {
            dry.push_back(course.id + ": " + std::to_string(above));
        }
    }
    CHECK(dry.empty());
    for (const std::string& where : dry) {
        std::fprintf(stderr, "water above its level: %s\n", where.c_str());
    }
}

TEST_CASE("every shipped tee has a floodlight, and none stands in a canopy, on a playing surface or in a line of play") {
    const floodlight_tuning& rules = shipped_content().tuning.floodlights;
    const float head_reach = rules.arm_length + rules.head_width * 0.5f;
    std::vector<std::string> wrong;
    for (const course_definition& course : shipped_content().courses) {
        game_state state = make_game_state(shipped_content(), save_data{});
        REQUIRE(start_course(state, course));
        const play_area& area = state.area;
        std::vector<hole_data> holes;
        for (std::size_t i = 0; i < state.course_holes.size(); ++i) {
            holes.push_back(place_hole(state.course_holes[i], state.world.hole_starts[i]));
        }
        const auto report = [&](const std::size_t hole, const std::string& what) {
            wrong.push_back(course.id + " hole " + std::to_string(hole + 1) + ": " + what);
        };
        for (const tee_box& box : area.tee_boxes) {
            if (std::none_of(area.floodlights.begin(), area.floodlights.end(), [&](const floodlight& light) {
                    return light.area_hole == box.hole && light.target == floodlight_target::tee;
                })) {
                report(box.hole, "no tee floodlight");
            }
        }
        for (const floodlight& light : area.floodlights) {
            if (std::any_of(area.trees.begin(), area.trees.end(), [&](const tree_instance& tree) {
                    return horizontal_distance(light.foot, tree.position) < tree.shape.leaf_radius + head_reach;
                })) {
                report(light.area_hole, "a floodlight in a canopy");
            }
            if (sample_area(area, light.foot).material != terrain_material::rough ||
                std::any_of(area.tee_boxes.begin(), area.tee_boxes.end(),
                            [&](const tee_box& box) { return on_tee_box(box, light.foot); })) {
                report(light.area_hole, "a floodlight on a playing surface");
            }
            for (std::size_t i = 0; i < holes.size(); ++i) {
                const tee_box* box = hole_tee_box(area.tee_boxes, i);
                if (in_line_of_play(light.foot, holes[i], box ? box->half_length : 0.0f, rules.play_line_half_width)) {
                    report(light.area_hole, "a floodlight in hole " + std::to_string(i + 1) + "'s line of play");
                }
            }
        }
    }
    CHECK(wrong.empty());
    for (const std::string& where : wrong) {
        std::fprintf(stderr, "%s\n", where.c_str());
    }
}

TEST_CASE("the shipped hub has mats, targets and cups but no holes, signs or round") {
    const auto& content = shipped_content();
    game_state state = make_game_state(content, save_data{});
    REQUIRE(start_hub(state, content.hub));
    CHECK(state.kind == place_kind::hub);
    CHECK(!state.round);
    CHECK(state.holes.empty()); CHECK(state.course_holes.empty());
    CHECK(state.area.signs.empty()); CHECK(state.area.way_signs.empty());
    CHECK(state.hub->tee_mats.size() == 29);
    CHECK(state.hub->targets.size() == 12);
    REQUIRE(state.area.cups.size() == 10);
    REQUIRE(state.area.bus);
    for (const auto& cup : state.area.cups) { CHECK(lie_at(state.area, cup.centre) == ball_lie::green); }
    for (const auto& target : state.hub->targets) {
        CHECK(horizontal_distance(target.board, target.position) < target.radius + 6.0f);
        CHECK(lie_at(state.area, target.position) == ball_lie::green);
    }
}

TEST_CASE("shipped hub: every arrival is the bus door, facing north, and the reserved pads are named") {
    const auto& content = shipped_content();
    game_state state = make_game_state(content, save_data{});
    REQUIRE(start_hub(state, content.hub));
    CHECK(horizontal_distance(state.player.position, state.area.bus->position) < 1.0f);
    CHECK(near(state.player.yaw, state.world.bus_stop->heading, .001f));
    CHECK(near(yaw_direction(state.player.yaw), glm::vec3(0, 0, -1), .001f));
    std::set<std::string> names;
    for (const auto& pad : state.hub->anchors.pads) { names.insert(pad.name); }
    CHECK(names.size() == state.hub->anchors.pads.size());
    for (const char* name : {"plaza", "clubhouse", "clubhouse_pro_shop", "clubhouse_bar", "clubhouse_simulator",
                             "clubhouse_notice_board", "clock_clubhouse", "starter_hut", "clock_starter_hut",
                             "departure_board", "car_park", "caddie_shack", "cart_barn"}) {
        CHECK(names.count(name) == 1);
    }
}

namespace {

// The hub's facilities as the player meets them: the first nine cups are the
// putting green's, the last the chipping green's, and a raised mat is a range
// bay, on the hill when it stands over 10 m up.
struct hub_facilities {
    glm::vec3 book;
    std::vector<glm::vec3> putting, chipping, bays, hill;
};

hub_facilities facilities_of(const game_state& state) {
    hub_facilities found{state.hub->anchors.book.position, {}, {}, {}, {}};
    found.putting.assign(state.hub->practice_cups.begin(), state.hub->practice_cups.begin() + 9);
    for (const auto& mat : state.hub->tee_mats) {
        (mat.raised ? (mat.position.y > 10.0f ? found.hill : found.bays) : found.chipping).push_back(mat.position);
    }
    return found;
}

float walk_along(const path_graph& graph, const std::vector<std::size_t>& route) {
    float metres = 0.0f;
    for (std::size_t i = 0; i + 1 < route.size(); ++i) { metres += horizontal_distance(graph.nodes[route[i]], graph.nodes[route[i + 1]]); }
    return metres;
}

// Metres along the paths from the door to the joint nearest `place` that the
// door's paths reach, then straight on.
float walk_metres(const path_graph& graph, const std::size_t door, const glm::vec3& place) {
    std::vector<std::size_t> order(graph.nodes.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::sort(order.begin(), order.end(), [&](const std::size_t a, const std::size_t b) {
        return horizontal_distance(graph.nodes[a], place) < horizontal_distance(graph.nodes[b], place); });
    for (const std::size_t node : order) {
        if (const auto route = route_along(graph, door, node)) {
            return walk_along(graph, *route) + horizontal_distance(graph.nodes[node], place);
        }
    }
    return std::numeric_limits<float>::max();
}

float nearest_walk(const path_graph& graph, const std::size_t door, const std::vector<glm::vec3>& places) {
    float nearest = std::numeric_limits<float>::max();
    for (const auto& place : places) { nearest = std::min(nearest, walk_metres(graph, door, place)); }
    return nearest;
}

}

// Where a shot from this mat is meant to go: down its aim, or a chip to the cup and 10 m past it.
glm::vec3 shot_end(const game_state& state, const hub_tee_mat& mat) {
    if (mat.raised) { return mat.aim; }
    const glm::vec3 cup = state.hub->practice_cups.back();
    return cup + safe_normalize(horizontal(cup - mat.position), glm::vec3(0, 0, -1)) * 10.0f;
}

float distance_to_segment(const glm::vec3& point, const glm::vec3& a, const glm::vec3& b) {
    const glm::vec3 along = horizontal(b - a);
    const float length_squared = std::max(glm::dot(along, along), 1.0e-6f);
    const float t = glm::clamp(glm::dot(horizontal(point - a), along) / length_squared, 0.0f, 1.0f);
    return horizontal_distance(point, a + along * t);
}

// The budgets are those of make_practice_ground.py's check_layout.
TEST_CASE("shipped hub: every facility is within its walking budget of the bus door, along the paths") {
    auto state = make_game_state(shipped_content(), save_data{});
    REQUIRE(start_hub(state, shipped_content().hub));
    const auto found = facilities_of(state);
    const auto graph = graph_of(state.area.cart_paths);
    const std::size_t door = nearest_node(graph, state.hub->arrival);
    CHECK(found.bays.size() == 20); CHECK(found.hill.size() == 3); CHECK(found.chipping.size() == 6);
    const auto within = [&](const std::vector<glm::vec3>& places, const float low, const float high) {
        const float walk = nearest_walk(graph, door, places);
        CHECK(walk >= low); CHECK(walk <= high);
    };
    within({found.book}, 8.0f, 13.0f);
    within(found.putting, 15.0f, 25.0f);
    within(found.chipping, 40.0f, 50.0f);
    within(found.bays, 60.0f, 70.0f);
    within(found.hill, 0.0f, 120.0f);
}

TEST_CASE("shipped hub: no shot crosses a path, a reserved pad or the flat bays, and bays are 3.5 m apart") {
    auto state = make_game_state(shipped_content(), save_data{});
    REQUIRE(start_hub(state, shipped_content().hub));
    const auto found = facilities_of(state);
    float east_bay = -1.0e9f;
    for (std::size_t i = 0; i < found.bays.size(); ++i) {
        east_bay = std::max(east_bay, found.bays[i].x);
        if (i > 0) { CHECK(near(found.bays[i].x - found.bays[i - 1].x, 3.5f, .001f)); }
    }
    for (const auto& mat : state.hub->tee_mats) {
        const bool hill = mat.position.y > 10.0f;
        const glm::vec3 end = shot_end(state, mat);
        const glm::vec3 along = horizontal(end - mat.position);
        const int steps = static_cast<int>(glm::length(along));
        for (int step = 4; step <= steps; ++step) {
            const glm::vec3 at = mat.position + along * (static_cast<float>(step) / static_cast<float>(steps));
            CHECK(distance_past_cart_paths(state.area.cart_paths, at) > 1.0f);
            for (const auto& pad : state.hub->anchors.pads) { CHECK(horizontal_distance(at, pad.position) > pad.reach); }
            if (hill) { CHECK(at.x > east_bay); }
        }
        if (hill) {
            CHECK(mat.position.z <= found.bays.front().z + .1f);
            CHECK(mat.position.x - east_bay > 40.0f);
        }
    }
}


TEST_CASE("motion interest needs a positive finite cell width") {
    for (const char* value : {"0.0", "-1.0", "1e100"}) {
        const auto result = parse_game_tuning_from_texts(shipped_tuning_with(
            "\"motion_cell_meters\": 100.0", std::string("\"motion_cell_meters\": ") + value));
        CHECK(!result.tuning);
        CHECK(result.error.find("server.motion_cell_meters") != std::string::npos);
    }
}


namespace {
// The shipped tuning with `edit` applied to its server section.
game_tuning_parse_result parse_shipped_with_server(const std::function<void(json&)>& edit) {
    std::vector<std::string> texts = json_texts_in_directory(std::filesystem::path(asset_root()) / tuning_path);
    int edited = 0;
    for (std::string& text : texts) {
        std::optional<json> root = parse_json(text);
        CHECK(root.has_value());
        if (!root || json_object(*root, "server") == nullptr) {
            continue;
        }
        edit((*root)["server"]);
        text = root->dump();
        ++edited;
    }
    CHECK(edited == 1);
    return parse_game_tuning_from_texts(texts);
}
}

TEST_CASE("the XP rollup needs positive keeps and batch, run at least once per shortest keep") {
    const std::vector<std::function<void(json&)>> edits{
        [](json& server) { server["xp_award_keep_hours"]["shot"] = 0.0; },
        [](json& server) { server["xp_award_keep_hours"]["dap"] = -1.0; },
        [](json& server) {  // shorter than the interval
            server["xp_award_keep_hours"]["movement"] = server["xp_rollup_interval_hours"].get<double>() / 2.0;
        },
        [](json& server) { server["xp_rollup_interval_hours"] = 0.0; },
        [](json& server) { server["xp_rollup_batch_awards"] = 0; },
    };
    for (const auto& edit : edits) {
        const game_tuning_parse_result result = parse_shipped_with_server(edit);
        CHECK(!result.tuning);
        CHECK(result.error.find("server XP rollup") != std::string::npos);
    }
    const game_tuning_parse_result missing_keep =
        parse_shipped_with_server([](json& server) { server["xp_award_keep_hours"].erase("item"); });
    CHECK(!missing_keep.tuning);
    CHECK(missing_keep.error.find("server.xp_award_keep_hours.item") != std::string::npos);
    // An interval equal to the shortest keep is allowed.
    CHECK(parse_shipped_with_server([](json& server) {
              for (auto& keep : server["xp_award_keep_hours"]) {
                  keep = server["xp_rollup_interval_hours"];
              }
          }).tuning);
}

TEST_CASE("slow walking factors are required finite fractions of walking speed") {
    const std::vector<std::string> shipped = json_texts_in_directory(std::filesystem::path(asset_root()) / tuning_path);
    for (const std::string section : {"pacing", "green_read"}) {
        const std::string field = section + ".walk_factor";
        for (const std::string value : {"0.0", "-1.0", "1.0", "1e100", "null", "missing"}) {
            std::vector<std::string> texts = shipped;
            int edited = 0;
            for (std::string& text : texts) {
                std::optional<json> root = parse_json(text);
                REQUIRE(root.has_value());
                if (json_object(*root, section.c_str()) == nullptr) {
                    continue;
                }
                if (value == "missing") {
                    (*root)[section].erase("walk_factor");
                } else {
                    const std::optional<json> replacement = parse_json(value);
                    REQUIRE(replacement.has_value());
                    (*root)[section]["walk_factor"] = *replacement;
                }
                text = root->dump();
                ++edited;
            }
            REQUIRE(edited == 1);
            const game_tuning_parse_result result = parse_game_tuning_from_texts(texts);
            CHECK(!result.tuning);
            CHECK(result.error.find(field) != std::string::npos);
        }
    }
}

TEST_CASE("shipped hub: the path from the bus door up the ramp reaches the level hill tee on foot") {
    auto state = make_game_state(shipped_content(), save_data{});
    REQUIRE(start_hub(state, shipped_content().hub));
    const auto found = facilities_of(state);
    const auto graph = graph_of(state.area.cart_paths);
    const auto route = route_along(graph, nearest_node(graph, state.hub->arrival), nearest_node(graph, found.hill.front()));
    REQUIRE(route);
    const std::vector<solid> moving;
    walk_world world{state.area, moving, state.tuning, state.tuning.player.walk_speed, nullptr};
    walker player; player.position = anchor_on_terrain(state.area, state.hub->arrival); player.vertical.y = player.position.y;
    for (const std::size_t node : *route) {
        const glm::vec3 target = graph.nodes[node];
        int steps = 0;
        while (horizontal_distance(player.position, target) > .15f && steps++ < 12000) {
            move_input input; input.forward = 1; input.yaw = quantise_yaw(yaw_towards(player.position, target));
            player = step_walker(player, input, world).after;
        }
        CHECK(horizontal_distance(player.position, target) <= .15f);
        CHECK(player.vertical.grounded);
    }
    CHECK(player.position.y > 15.0f);
    // Nine cups on one green: a tier on its east side and a break on its west.
    CHECK(sample_area(state.area, state.area.cups[0].centre).green_stimp_feet == 10);
    CHECK(state.area.cups[5].centre.y - state.area.cups[4].centre.y > .3f);
    CHECK(std::abs(sample_area(state.area, state.area.cups[3].centre).normal.z) > .02f);
}

TEST_CASE("shipped hub: the parked bus stands level on its pad and its door is reachable on foot") {
    auto state = make_game_state(shipped_content(), save_data{});
    REQUIRE(start_hub(state, shipped_content().hub));
    REQUIRE(state.area.bus);
    const auto parked = std::find_if(state.area.props.begin(), state.area.props.end(),
        [](const static_prop& prop) { return prop.model == "hub_bus"; });
    REQUIRE(parked != state.area.props.end());
    const auto& model = test_props().at("hub_bus");
    for (const char* wheel : {"wheel_contact_fl", "wheel_contact_fr", "wheel_contact_rl", "wheel_contact_rr"}) {
        CHECK(model.point(wheel).y == 0);
        const auto contact = prop_point(*parked, model.point(wheel));
        CHECK(std::abs(contact.y - terrain_height(state.area, contact)) < .02f);
    }
    const std::vector<solid> moving;
    walk_world world{state.area, moving, state.tuning, state.tuning.player.walk_speed, nullptr};
    walker player; player.position = anchor_on_terrain(state.area, state.hub->anchors.book.position);
    player.vertical.y = player.position.y;
    for (int steps = 0; horizontal_distance(player.position, state.area.bus->position) > .15f && steps < 4000; ++steps) {
        move_input input; input.forward = 1; input.yaw = quantise_yaw(yaw_towards(player.position, state.area.bus->position));
        player = step_walker(player, input, world).after;
    }
    state.player.position = player.position;
    for (const auto mode : {play_mode::offline, play_mode::online}) {
        state.play = mode;
        const auto found = nearest_interactable(state);
        REQUIRE(found); CHECK(found->kind == interactable_kind::bus);
    }
}

namespace {

// The shipped courses' bus access paths are carried by their cart roads. The
// route starts 40 m back along the road nearest the bus's approach (or at the
// road's end, if it is shorter), whichever way is longer, and follows its
// vertices to the approach.
std::vector<glm::vec3> route_to_bus(const game_state& state) {
    const glm::vec3 approach = state.area.bus->position;
    const float reach = 40.0f / state.tuning.scale.meters_per_world_unit;
    std::vector<glm::vec3> best;
    float nearest = std::numeric_limits<float>::max();
    for (const course_world_cart_road& road : state.world.cart_roads) {
        for (std::size_t i = 0; i < road.polyline.size(); ++i) {
            const float gap = horizontal_distance(road.polyline[i], approach);
            if (gap >= nearest) { continue; }
            nearest = gap;
            best.clear();
            for (const int direction : {-1, 1}) {
                std::vector<glm::vec3> back{road.polyline[i]};
                float length = 0.0f;
                for (long j = static_cast<long>(i) + direction; j >= 0 && j < static_cast<long>(road.polyline.size()); j += direction) {
                    const float leg = horizontal_distance(back.back(), road.polyline[j]);
                    if (length + leg > reach) {
                        back.push_back(glm::mix(back.back(), road.polyline[j], (reach - length) / leg));
                        break;
                    }
                    length += leg;
                    back.push_back(road.polyline[j]);
                }
                if (back.size() > best.size()) { best = back; }
            }
            std::reverse(best.begin(), best.end());
        }
    }
    best.push_back(approach);
    return best;
}

// Steps a walker along `route` with plain forward input, as the game does, and
// reports whether it ends within reach of the bus. It gives up on a leg when
// it stops getting closer.
bool walks_to_bus(game_state& state, const std::vector<glm::vec3>& route) {
    const std::vector<solid> moving;
    const walk_world world{state.area, moving, state.tuning, state.tuning.player.walk_speed, nullptr};
    walker player;
    player.position = anchor_on_terrain(state.area, route.front());
    player.vertical.y = player.position.y;
    for (const glm::vec3& target : route) {
        float closest = horizontal_distance(player.position, target);
        int since_closer = 0;
        for (int steps = 0; closest > .15f && since_closer < 120 && steps < 20000; ++steps) {
            move_input input; input.forward = 1; input.yaw = quantise_yaw(yaw_towards(player.position, target));
            player = step_walker(player, input, world).after;
            const float gap = horizontal_distance(player.position, target);
            if (gap < closest - .01f) { closest = gap; since_closer = 0; } else { ++since_closer; }
        }
        if (closest > .15f) { return false; }
    }
    state.player.position = player.position;
    const auto found = nearest_interactable(state);
    return found && found->kind == interactable_kind::bus;
}

// A walker-stopping fence square around `centre`, `half_side` out: nothing
// can walk in or out.
void fence_in(game_state& state, const glm::vec3& centre, const float half_side) {
    for (const glm::vec3 corner : {glm::vec3(-1, 0, -1), glm::vec3(1, 0, -1), glm::vec3(1, 0, 1), glm::vec3(-1, 0, 1)}) {
        const glm::vec3 next = glm::vec3(-corner.z, 0, corner.x);
        solid wall;
        wall.shape = solid_shape::wall; wall.kind = solid_kind::net;
        wall.base = anchor_on_terrain(state.area, centre + corner * half_side);
        wall.end = anchor_on_terrain(state.area, centre + next * half_side);
        wall.radius = .1f; wall.height = 3.0f; wall.stops_walker = true;
        state.area.solids.push_back(wall);
    }
    state.area.solids_grid = build_solid_grid(state.area.solids, solid_grid_cell_size);
}

}  // namespace

TEST_CASE("shipped courses: each has a bus standing level on its pad, reached by walking its path from up the road") {
    const auto& model = test_props().at("hub_bus");
    std::vector<std::string> wrong;
    for (const course_definition& course : shipped_content().courses) {
        auto state = make_game_state(shipped_content(), save_data{});
        REQUIRE(start_course(state, course));
        REQUIRE(state.world.bus_stop);
        REQUIRE(state.area.bus);
        const auto parked = std::find_if(state.area.props.begin(), state.area.props.end(),
            [](const static_prop& prop) { return prop.model == "hub_bus"; });
        REQUIRE(parked != state.area.props.end());
        for (const char* wheel : {"wheel_contact_fl", "wheel_contact_fr", "wheel_contact_rl", "wheel_contact_rr"}) {
            const auto contact = prop_point(*parked, model.point(wheel));
            CHECK(std::abs(contact.y - terrain_height(state.area, contact)) < .02f);
        }
        CHECK(sample_area(state.area, state.area.bus->position).material != terrain_material::water);

        const std::vector<glm::vec3> route = route_to_bus(state);
        REQUIRE(route.size() >= 2);
        game_state walled = state;
        if (!walks_to_bus(state, route)) { wrong.push_back(course.id + ": the path does not lead on foot to the bus"); }
        // Control: the same walk, with the door fenced in (inside where it starts), must fail.
        const float fence_half_side = std::min(6.0f / walled.tuning.scale.meters_per_world_unit,
                                               horizontal_distance(route.front(), walled.area.bus->position) * .4f);
        fence_in(walled, walled.area.bus->position, fence_half_side);
        if (walks_to_bus(walled, route)) { wrong.push_back(course.id + ": walked through a fence round the bus"); }
    }
    CHECK(wrong.empty());
    for (const std::string& where : wrong) {
        std::fprintf(stderr, "%s\n", where.c_str());
    }
}

TEST_CASE("shipped hub: shelterbelts, a wooded crest and hedges edge it, and no tree, hedge or car blocks a shot, a path or a pad") {
    auto state = make_game_state(shipped_content(), save_data{});
    REQUIRE(start_hub(state, shipped_content().hub));
    int trees = 0, bushes = 0, west = 0, north = 0, crest = 0, south = 0;
    std::set<std::string> species;
    for (const auto& plant : state.area.trees) {
        const bool bush = plant.shape.kind == tree_kind::bush;
        const float radius = plant.shape.leaf_radius;
        const glm::vec3 at = plant.position;
        (bush ? bushes : trees) += 1;
        if (!bush) { species.insert(plant.species); }
        west += !bush && at.x < -85.0f; north += !bush && at.z < -325.0f; crest += !bush && at.x > 130.0f; south += bush && at.z > 80.0f;
        // Nothing stands in the lane of a path or over a pad.
        CHECK(distance_past_cart_paths(state.area.cart_paths, at) > radius);
        for (const auto& pad : state.hub->anchors.pads) { CHECK(horizontal_distance(at, pad.position) > pad.reach + radius); }
        // Nor on a firing line, with the ball's plausible flight beside it: 10 m and 12% of its length.
        for (const auto& mat : state.hub->tee_mats) {
            const glm::vec3 end = shot_end(state, mat);
            CHECK(distance_to_segment(at, mat.position, end) > radius + 10.0f + .12f * horizontal_distance(mat.position, end));
        }
    }
    CHECK(trees > 300); CHECK(bushes > 300);
    CHECK(west > 50); CHECK(north > 50); CHECK(crest > 50); CHECK(south > 100);
    for (const char* name : {"oak", "beech", "birch", "willow", "spruce"}) { CHECK(species.count(name) == 1); }
    int cars = 0;
    for (const auto& prop : state.area.props) {
        if (prop.model.rfind("hub_car_", 0) != 0) { continue; }
        ++cars;
        for (const auto& mat : state.hub->tee_mats) { CHECK(distance_to_segment(prop.position, mat.position, shot_end(state, mat)) > 10.0f); }
        for (const auto& pad : state.hub->anchors.pads) {
            if (pad.name != "car_park") { CHECK(horizontal_distance(prop.position, pad.position) > pad.reach); }
        }
        CHECK(distance_past_cart_paths(state.area.cart_paths, prop.position) < 0.0f);
    }
    CHECK(cars >= 5);
}

// How far the shipped sand wedge, swung back `backswing` on a flat fairway in
// still air, has gone when it rests.
static float shipped_sand_wedge_total(const float backswing) {
    const game_content& content = shipped_content();
    const hole_data hole = straight_hole(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, 600.0f), 80.0f);
    const play_area area = hole_area(hole, content.tuning);
    const glm::vec3 start = anchor_on_terrain(area, glm::vec3(0.0f, 0.0f, 20.0f));
    shot_course course = make_shot_course(area, 0, weather_state{}, place_definition{}, {}, content.tuning);
    course.hole.pin = hole.pin_position;
    const club_definition* wedge = find_club(content.clubs, "sand_wedge");
    if (wedge == nullptr) {
        CHECK(wedge != nullptr);
        return 0.0f;
    }
    shot_setup input = stock_setup(*wedge, lie_at(area, start), start, 0.0f, handedness::right, 0.0f, content.tuning.setup);
    input.backswing = backswing;
    return simulate_shot(input, course, content.tuning, content.clubs).rest_position.z - start.z;
}

TEST_CASE("the shipped speed curve makes a short swing a short chip") {
    const game_tuning& tuning = shipped_content().tuning;
    CHECK(near(backswing_speed_share(*find_club(shipped_content().clubs, "sand_wedge"), 0.0f, tuning.swing), 0.0f));
    // The dial's shortest swing barely moves the ball.
    CHECK(shipped_sand_wedge_total(tuning.setup.backswing_step_short) < 1.5f);
    // A 4 m chip takes a visible backswing.
    CHECK(shipped_sand_wedge_total(0.07f) < 4.0f);
    CHECK(shipped_sand_wedge_total(0.12f) > 4.0f);
    // A dial step through the short chips moves the ball about a metre or so.
    const setup_limits limits = setup_limits_for(*find_club(shipped_content().clubs, "sand_wedge"), tuning.setup);
    const float next = stepped_backswing(0.1f, 1, limits);
    CHECK(shipped_sand_wedge_total(next) - shipped_sand_wedge_total(0.1f) < 1.5f);
}

TEST_CASE("every shipped area's flagsticks fit the block their sun shadows are held in, with room to spare") {
    std::size_t most = 0;
    std::string most_where;
    const auto count = [&](game_state& state, const std::string& where) {
        refresh_static_anchor_cache(state);
        const std::size_t pins = state.static_anchors.pins.size();
        CHECK(pins <= static_cast<std::size_t>(max_shadow_flagsticks));
        if (pins > static_cast<std::size_t>(max_shadow_flagsticks)) {
            std::fprintf(stderr, "%s has %d flagsticks, the shadow block holds %d\n", where.c_str(), static_cast<int>(pins), max_shadow_flagsticks);
        }
        if (pins > most) {
            most = pins;
            most_where = where;
        }
    };
    for (const course_definition& course : shipped_content().courses) {
        game_state state = make_game_state(shipped_content(), save_data{});
        REQUIRE(start_course(state, course));
        count(state, course.id);
    }
    game_state hub = make_game_state(shipped_content(), save_data{});
    REQUIRE(start_hub(hub, shipped_content().hub));
    count(hub, "the practice ground");
    CHECK(most > 0U);
    // Growing an area by a few holes or targets must not need the block grown with it.
    CHECK(most + 4U <= static_cast<std::size_t>(max_shadow_flagsticks));
    if (most + 4U > static_cast<std::size_t>(max_shadow_flagsticks)) {
        std::fprintf(stderr, "%s has %d flagsticks\n", most_where.c_str(), static_cast<int>(most));
    }
}
