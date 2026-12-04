#include "core/app.h"

#include "game/content_files.h"
#include "renderer/gl_loader.h"
#include "renderer/scene_capture.h"

#include <cmath>
#include <cstddef>
#include <ctime>
#include <filesystem>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

// Saved to <pref>/captures/capture_<time>: .json (the view, to draw again with
// golfpp-picture-check --capture, and its faulty pixels) and .f32 (the scene
// before picture processing, RGB floats, bottom row first).
void app::capture_scene(const render_data& data) {
    char* pref = SDL_GetPrefPath("golfplusplus", "golf++");
    const std::filesystem::path directory = std::filesystem::path(pref != nullptr ? pref : "") / "captures";
    SDL_free(pref);
    std::error_code made;
    std::filesystem::create_directories(directory, made);

    const framebuffer& target = renderer_.scene_target();
    std::vector<glm::vec4> scene(static_cast<std::size_t>(target.width()) * static_cast<std::size_t>(target.height()));
    target.bind();
    glReadPixels(0, 0, target.width(), target.height(), GL_RGBA, GL_FLOAT, scene.data());
    framebuffer::bind_default();

    const sky_controls sky = shown_sky();
    const double local_day = course_game_day(game_, sky, game_.local_unix_ms) + static_cast<double>(game_.place.sky.utc_offset_hours) / 24.0;
    scene_capture capture;
    capture.course = game_.place.id;
    capture.eye = data.camera_position;
    capture.target = data.camera_target;
    capture.fov_degrees = data.camera_fov_degrees;
    capture.clock_seconds = data.clock_seconds;
    capture.hour = course_hour(game_, sky, game_.local_unix_ms);
    capture.date = static_cast<std::int64_t>(std::floor(local_day));
    capture.weather = weather_shown_.shown;
    capture.wind = data.weather.surface_wind;
    capture.magnification = data.show_rangefinder ? data.rangefinder_eyepiece.magnification : 0.0f;
    capture.scene_lines = renderer_.scene_lines();
    SDL_GetWindowSizeInPixels(window_.sdl_window(), &capture.window_width, &capture.window_height);
    const hot_pixels found = find_hot_pixels(scene, target.width(), renderer_.camcorder_look(), data.lighting.exposure);

    json record = scene_capture_json(capture);
    record["scene_width"] = target.width();
    record["scene_height"] = target.height();
    record["hot_pixels"] = hot_pixels_json(found);
    const std::string stem = "capture_" + std::to_string(static_cast<long long>(std::time(nullptr)));
    std::vector<float> values;
    values.reserve(scene.size() * 3);
    for (const glm::vec4& pixel : scene) { values.insert(values.end(), {pixel.r, pixel.g, pixel.b}); }
    const std::string floats(reinterpret_cast<const char*>(values.data()), values.size() * sizeof(float));
    const bool saved = replace_text_file(directory / (stem + ".json"), record.dump(2) + "\n") &&
                       replace_text_file(directory / (stem + ".f32"), floats);
    SDL_Log("Capture %s %s: %d non-finite, %d past the smear threshold", (directory / stem).string().c_str(),
            saved ? "saved" : "NOT SAVED", found.non_finite, found.over_smear);
}
