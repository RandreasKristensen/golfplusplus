#include "blip_sweep_check.h"

#include "game/content_files.h"
#include "game/sky_clock.h"
#include "physics/vector_math.h"
#include "picture_rig.h"
#include "renderer/scene_capture.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include <glm/trigonometric.hpp>

namespace {
constexpr int sweep_lines = 360;
constexpr int sweep_window_height = 1080;
constexpr float fov_degrees = 60.0f;
constexpr float eye_height = 1.7f;
constexpr float flag_height = 1.5f;  // looked at: about where a flag flies
constexpr std::array<float, 4> line_shares{0.0f, 0.25f, 0.5f, 0.75f};
constexpr std::array<float, 2> ring_meters{40.0f, 120.0f};
constexpr int ring_bearings = 6;
constexpr float yaw_span_degrees = 12.0f;
constexpr float yaw_step_degrees = 0.3f;
constexpr std::array<float, 2> pitch_degrees{0.0f, -2.0f};
constexpr int settle_frames = 4;    // a new eye's grass tiles are fetched over its first frames
constexpr int most_captures = 200;  // per course: past this the sweep has said enough

struct sweep_case {
    const char* name;
    float hour;
    float cloud;
    float wind;  // m/s
    bool lamps;  // floodlights lit, whose lamps are meant to smear: only a non-finite pixel is a fault
};

// The owner's one clear sighting was on an overcast day.
const std::array<sweep_case, 3> cases{{{"overcast", 13.0f, 1.0f, 3.0f, false}, {"clear", 16.0f, 0.0f, 1.0f, false}, {"night", 24.0f, 0.0f, 1.0f, true}}};

std::vector<glm::vec3> eyes_for(const play_area& area, const glm::vec3& tee, const glm::vec3& pin) {
    std::vector<glm::vec2> spots;
    for (const float share : line_shares) {
        const glm::vec3 at = tee + (pin - tee) * share;
        spots.emplace_back(at.x, at.z);
    }
    for (const float meters : ring_meters) {
        for (int b = 0; b < ring_bearings; ++b) {
            const float turn = 6.2831853f * (static_cast<float>(b) + 0.5f) / static_cast<float>(ring_bearings);
            spots.emplace_back(pin.x + meters * std::cos(turn), pin.z + meters * std::sin(turn));
        }
    }
    std::vector<glm::vec3> eyes;
    for (const glm::vec2& spot : spots) { eyes.push_back(anchor_on_terrain(area, glm::vec3(spot.x, 0.0f, spot.y)) + world_up * eye_height); }
    return eyes;
}

// The way `yaw` and `pitch` degrees turned from `look`.
glm::vec3 turned(const glm::vec3& look, const float yaw, const float pitch) {
    const float heading = std::atan2(look.x, look.z) + glm::radians(yaw);
    const float rise = std::atan2(look.y, std::sqrt(look.x * look.x + look.z * look.z)) + glm::radians(pitch);
    return glm::vec3(std::sin(heading) * std::cos(rise), std::sin(rise), std::cos(heading) * std::cos(rise));
}
}

blip_sweep_result run_blip_sweep(const check_course& course, const course_definition& definition, const game_content& content,
                                 const lighting_palette& palette, const std::string& asset_root, SDL_Window* window,
                                 const std::filesystem::path& out, const std::optional<int> only_hole) {
    blip_sweep_result result;
    std::error_code made;
    std::filesystem::create_directories(out, made);
    picture_rig rig;
    if (!rig.init(window, course, content, palette, asset_root, sweep_window_height, sweep_lines)) { return result; }
    const game_state& game = course.game;
    const std::size_t holes = std::min(game.static_anchors.tees.size(), game.static_anchors.pins.size());
    const std::int64_t date = days_from_civil(1989, 6, 21);
    float clock = 3.0f;
    for (const sweep_case& condition : cases) {
        shown_weather shown;
        shown.cloud = condition.cloud;
        sky_controls sky;
        sky.pinned_hour = condition.hour;
        sky.pinned_date = date;
        rig.set_sky(sky, shown);
        for (std::size_t hole = 0; hole < holes; ++hole) {
            if (only_hole && static_cast<int>(hole) + 1 != *only_hole) { continue; }
            const auto start = std::chrono::steady_clock::now();
            const glm::vec3 pin = game.static_anchors.pins[hole];
            long long views = 0;
            int faulty = 0;
            for (const glm::vec3& eye : eyes_for(game.area, game.static_anchors.tees[hole], pin)) {
                const glm::vec3 look = safe_normalize(pin + world_up * flag_height - eye, glm::vec3(0.0f, 0.0f, 1.0f));
                rig_camera camera;
                camera.eye = eye;
                camera.fov_degrees = fov_degrees;
                camera.wind = glm::vec2(0.8f, 0.6f) * condition.wind;
                camera.trees = true;
                camera.ponds = true;
                camera.world = true;
                camera.target = eye + look;
                camera.clock_seconds = clock;
                for (int frame = 0; frame < settle_frames; ++frame) { rig.capture(camera); }
                for (const float pitch : pitch_degrees) {
                    for (float yaw = -yaw_span_degrees; yaw <= yaw_span_degrees + 0.001f; yaw += yaw_step_degrees) {
                        // The flags flap on: each view a slightly later moment.
                        clock += 0.05f;
                        camera.clock_seconds = clock;
                        camera.target = eye + turned(look, yaw, pitch);
                        const rig_capture picture = rig.capture(camera);
                        ++views;
                        if (picture.scene.empty()) { continue; }
                        const hot_pixels found =
                            find_hot_pixels(picture.scene, picture.scene_width, rig.picture().camcorder, rig.lighting().exposure, 8);
                        if (found.non_finite + (condition.lamps ? 0 : found.over_smear) == 0 || result.faulty >= most_captures) { continue; }
                        scene_capture view;
                        view.course = definition.id;
                        view.eye = camera.eye;
                        view.target = camera.target;
                        view.fov_degrees = camera.fov_degrees;
                        view.clock_seconds = camera.clock_seconds;
                        view.hour = condition.hour;
                        view.date = date;
                        view.weather = shown;
                        view.wind = glm::vec3(camera.wind.x, 0.0f, camera.wind.y);
                        view.scene_lines = sweep_lines;
                        view.window_width = picture.final_width;
                        view.window_height = picture.final_height;
                        json record = scene_capture_json(view);
                        record["hot_pixels"] = hot_pixels_json(found);
                        const std::string name = definition.id + "_" + std::to_string(result.faulty + 1) + ".json";
                        replace_text_file(out / name, record.dump(2) + "\n");
                        std::printf("    FOUND %s: hole %zu, %s, %d non-finite, %d past the smear threshold\n", name.c_str(), hole + 1,
                                    condition.name, found.non_finite, found.over_smear);
                        ++faulty;
                        ++result.faulty;
                    }
                }
            }
            result.views += views;
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            std::printf("  %s hole %zu: %lld views, %d faulty, %.0f s\n", condition.name, hole + 1, views, faulty, seconds);
        }
    }
    rig.shutdown();
    result.ran = true;
    return result;
}
