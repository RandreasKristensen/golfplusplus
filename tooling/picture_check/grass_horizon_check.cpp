#include "grass_horizon_check.h"

#include "core/render_frame.h"
#include "grass_motion_check.h"
#include "picture_rig.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {
constexpr int check_lines = 360;
constexpr int check_window_height = 1080;
constexpr float fov_degrees = 60.0f;
constexpr float eye_height = 0.03f;  // below most blades' tips (blade_height_meters)
constexpr float wind_meters_per_second = 6.0f;
const glm::vec3 magenta(1.0f, 0.0f, 1.0f);

struct condition {
    const char* name;
    float hour;
    bool winter;
};
const std::array<condition, 2> conditions{{{"noon", 13.0f, false}, {"night", 24.0f, true}}};

bool write_picture(const std::filesystem::path& path, const std::vector<glm::vec4>& pixels, const int width, const int height) {
    std::vector<std::array<std::uint8_t, 3>> rgb;
    rgb.reserve(pixels.size());
    const auto byte_of = [](const float value) {
        return static_cast<std::uint8_t>(std::lround(255.0f * std::pow(std::clamp(value, 0.0f, 1.0f), 1.0f / 2.2f)));
    };
    for (const glm::vec4& pixel : pixels) { rgb.push_back({byte_of(pixel.r), byte_of(pixel.g), byte_of(pixel.b)}); }
    return write_check_bmp(path, width, height, rgb);
}
}

grass_horizon_result check_grass_horizon(const check_course& course, const game_content& content, const lighting_palette& palette,
                                         const std::string& asset_root, SDL_Window* window, const std::filesystem::path& out) {
    grass_horizon_result result;
    const motion_run run = longest_rough_run(course.grass);
    if (run.length < 20.0f) {
        std::printf("  grass horizon: no rough run of 20 m (best %.0f m)\n", run.length);
        return result;
    }
    picture_rig rig;
    if (!rig.init(window, course, content, palette, asset_root, check_window_height, check_lines)) { return result; }
    result.ran = true;
    for (const condition& when : conditions) {
        rig.set_conditions(when.hour, when.winter, shown_target(course.game.weather));
        // Along the run from its start, then back along it from its far end.
        for (int leg = 0; leg < 2; ++leg) {
            const glm::vec2 at = leg == 0 ? run.start : run.start + run.heading * run.length;
            const glm::vec2 way = leg == 0 ? run.heading : -run.heading;
            rig_camera camera;
            camera.eye = anchor_on_terrain(course.game.area, glm::vec3(at.x, 0.0f, at.y)) + glm::vec3(0.0f, eye_height, 0.0f);
            camera.target = camera.eye + glm::vec3(way.x, 0.0f, way.y);
            camera.fov_degrees = fov_degrees;
            camera.clock_seconds = 3.0f;
            camera.wind = glm::vec2(wind_meters_per_second, 0.0f);
            rig_capture sky;
            // A new pose's grass tiles are fetched over the first frames.
            rig.clear_scene_to(std::nullopt);
            for (int frame = 0; frame < 4; ++frame) { sky = rig.capture(camera); }
            rig.clear_scene_to(magenta);
            const rig_capture cleared = rig.capture(camera);
            rig.clear_scene_to(std::nullopt);
            ++result.pictures;
            // The level view's horizon is the picture's middle row; rows are bottom first.
            for (int y = sky.scene_height / 2 + 1; y < sky.scene_height; ++y) {
                for (int x = 0; x < sky.scene_width; ++x) {
                    const glm::vec4& pixel = sky.scene[static_cast<std::size_t>(y * sky.scene_width + x)];
                    result.blade_pixels += pixel.g > pixel.r && pixel.g > pixel.b ? 1 : 0;
                }
            }
            if (sky.scene.empty() || sky.scene != cleared.scene) {
                std::size_t differing = 0;
                for (std::size_t i = 0; i < std::min(sky.scene.size(), cleared.scene.size()); ++i) {
                    differing += sky.scene[i] != cleared.scene[i] ? 1U : 0U;
                }
                const std::string name = std::string(when.name) + "_" + std::to_string(leg);
                std::printf("  grass horizon %s: %zu pixels show the cleared colour\n", name.c_str(), differing);
                ++result.failures;
                write_picture(out / ("grass_horizon_" + name + "_sky.bmp"), sky.scene, sky.scene_width, sky.scene_height);
                write_picture(out / ("grass_horizon_" + name + "_magenta.bmp"), cleared.scene, cleared.scene_width,
                              cleared.scene_height);
            }
        }
    }
    rig.shutdown();
    return result;
}
