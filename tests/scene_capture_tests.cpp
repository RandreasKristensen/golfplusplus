#include "doctest.h"

#include "renderer/scene_capture.h"

#include <cmath>
#include <limits>
#include <vector>

#include <glm/vec4.hpp>

namespace {
camcorder_style metering() {
    camcorder_style style;
    style.middle_grey = 0.18f;
    style.iris_min_stops = -4.0f;
    style.iris_max_stops = 4.0f;
    style.smear_threshold = 5.5f;
    return style;
}
}

TEST_CASE("a captured view reads back exactly as it was written") {
    scene_capture capture;
    capture.course = "hedensted_golf_klub";
    capture.eye = glm::vec3(12.3456789f, 4.25f, -987.654321f);
    capture.target = glm::vec3(13.0f, 4.0f, -986.0f);
    capture.fov_degrees = 61.5f;
    capture.clock_seconds = 1234.5678f;
    capture.hour = 13.123456f;
    capture.date = 7294;
    capture.weather.cloud = 0.8f;
    capture.weather.wetness = 0.25f;
    capture.wind = glm::vec3(2.5f, 0.0f, -1.0f);
    capture.magnification = 6.0f;
    capture.scene_lines = 360;
    capture.window_width = 1920;
    capture.window_height = 1080;
    const std::optional<json> text = parse_json(scene_capture_json(capture).dump());
    REQUIRE(text.has_value());
    const parsed<scene_capture> read = read_scene_capture(*text);
    REQUIRE(read.value.has_value());
    CHECK(read.value->course == capture.course);
    CHECK(read.value->eye == capture.eye);
    CHECK(read.value->target == capture.target);
    CHECK(read.value->clock_seconds == capture.clock_seconds);
    CHECK(read.value->hour == capture.hour);
    CHECK(read.value->date == capture.date);
    CHECK(read.value->weather.cloud == capture.weather.cloud);
    CHECK(read.value->weather.wetness == capture.weather.wetness);
    CHECK(read.value->wind == capture.wind);
    CHECK(read.value->magnification == capture.magnification);
    CHECK(read.value->window_width == 1920);

    json broken = scene_capture_json(capture);
    broken.erase("eye");
    CHECK(!read_scene_capture(broken).value.has_value());
    CHECK(read_scene_capture(broken).error.find("eye") != std::string::npos);
}

TEST_CASE("the faulty pixels are the non-finite and those the smear would spread, the non-finite first") {
    const int width = 64;
    std::vector<glm::vec4> scene(64 * 64, glm::vec4(0.18f, 0.18f, 0.18f, 1.0f));
    const hot_pixels clean = find_hot_pixels(scene, width, metering(), 1.0f);
    CHECK(clean.non_finite == 0);
    CHECK(clean.over_smear == 0);
    CHECK(clean.worst.empty());
    CHECK(std::abs(clean.exposure - 1.0f) < 1.0e-5f);

    scene[1 * 64 + 1] = glm::vec4(std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, 1.0f);
    scene[3 * 64 + 2] = glm::vec4(std::numeric_limits<float>::infinity(), 1.0f, 1.0f, 1.0f);
    scene[2 * 64 + 1] = glm::vec4(40.0f, 40.0f, 40.0f, 1.0f);  // past 5.5 once exposed
    scene[2 * 64 + 2] = glm::vec4(0.9f, 0.9f, 0.9f, 1.0f);     // bright, but under it
    const hot_pixels found = find_hot_pixels(scene, width, metering(), 1.0f);
    CHECK(found.non_finite == 2);
    CHECK(found.over_smear == 1);
    REQUIRE(found.worst.size() == 3);
    // The iris meters the finite pixels only.
    CHECK(std::isfinite(found.exposure));
    CHECK(found.worst[0].x == 1);
    CHECK(found.worst[0].y == 1);
    CHECK(found.worst[1].x == 2);
    CHECK(found.worst[1].y == 3);
    CHECK(found.worst[2].x == 1);
    CHECK(found.worst[2].y == 2);
    // A non-finite value is written as a string, so the report stays JSON.
    CHECK(parse_json(hot_pixels_json(found).dump()).has_value());
}
