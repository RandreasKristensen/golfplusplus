#pragma once

// A captured view, to catch a picture fault where it was seen and draw it again
// (the god mode's capture key, golfpp-picture-check --capture): where the camera
// stood and looked, the course, its clock and the weather drawn, and the scene's
// faulty pixels: those not finite or past the camcorder's smear threshold, which
// the smear spreads down their column and the bloom round them. GL-free.

#include "game/json_util.h"
#include "game/picture_loader.h"
#include "game/weather_lighting.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

struct scene_capture {
    std::string course;  // the course's id
    glm::vec3 eye{0.0f};
    glm::vec3 target{0.0f, 0.0f, 1.0f};
    float fov_degrees = 0.0f;
    float clock_seconds = 0.0f;  // the renderer's clock: sway, waves, flags
    float hour = 0.0f;           // on the course's clock
    std::int64_t date = 0;       // days since 1970-01-01 on the course's clock
    shown_weather weather;
    glm::vec3 wind{0.0f};        // the surface wind drawn, m/s
    float magnification = 0.0f;  // above 0: through the rangefinder
    int scene_lines = 0;
    int window_width = 0;
    int window_height = 0;
};

json scene_capture_json(const scene_capture& capture);
// Nullopt and what is wrong when `value` is not a capture.
parsed<scene_capture> read_scene_capture(const json& value);

struct hot_pixel {
    int x = 0;  // from the left
    int y = 0;  // from the bottom
    glm::vec3 color{0.0f};
};

struct hot_pixels {
    int non_finite = 0;
    int over_smear = 0;
    float exposure = 0.0f;         // the iris as metered from this scene
    std::vector<hot_pixel> worst;  // the non-finite first, then the brightest
};

// The scene's pixels (linear, bottom row first, `width` to a row) the
// camcorder would smear: not finite, or brighter than the smear's threshold
// once exposed as the iris meters the finite rest at rest
// (renderer/camcorder_pass.h), `time_exposure` the time of day's
// (render_lighting::exposure). At most `kept` are listed.
hot_pixels find_hot_pixels(const std::vector<glm::vec4>& scene, int width, const camcorder_style& style, float time_exposure,
                           std::size_t kept = 32);

json hot_pixels_json(const hot_pixels& found);
