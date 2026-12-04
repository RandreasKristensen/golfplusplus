#include "eyepiece_check.h"

#include "core/render_frame.h"
#include "game/rangefinder.h"
#include "game/sky_clock.h"
#include "picture_rig.h"
#include "physics/vector_math.h"
#include "renderer/online_overlay.h"
#include "renderer/rangefinder_overlay.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {
constexpr int check_lines = 360;
constexpr int check_window_height = 1080;
constexpr float fov_degrees = 60.0f;
constexpr int headings = 4;
constexpr float pond_distance_meters = 25.0f;
constexpr float wind_meters_per_second = 6.0f;

struct condition {
    const char* name;
    float hour;
    bool winter;
};
// The middle of the course's largest pond, if it has one.
std::optional<glm::vec3> largest_pond(const render_water& water) {
    std::optional<glm::vec3> pond;
    float largest = 0.0f;
    for (std::size_t i = 2; i < water.triangles.size(); i += 3) {
        const glm::vec3 a = water.triangles[i - 2].position;
        const glm::vec3 b = water.triangles[i - 1].position;
        const glm::vec3 c = water.triangles[i].position;
        const float area = std::abs(glm::cross(b - a, c - a).y);
        if (area > largest) {
            largest = area;
            pond = (a + b + c) / 3.0f;
        }
    }
    return pond;
}

const std::array<condition, 2> conditions{{{"noon", 13.0f, false}, {"night", 24.0f, true}}};

// The tag's height over a figure's feet as core/render_online.cpp raises it, and the figure's body.
constexpr float tag_height_share = 1.30f;
constexpr float figure_height_share = 1.10f;
constexpr float figure_half_width_meters = 0.35f;
constexpr float tag_over_head_tolerance = 0.12f;
constexpr float noon_hour = 12.0f;

struct tagged_figure {
    const char* name;
    float ahead_meters;
    float left_meters;
};
// The first, second, third and fifth stand in the eyepiece's view with its zoom, the fourth leaves it with the zoom
// and the last is outside it in the main picture.
const std::array<tagged_figure, 6> tagged_figures{{{"MID", 40.0f, 0.0f},
                                                   {"NEAR", 40.0f, 1.8f},
                                                   {"FAR_R", 40.0f, -4.0f},
                                                   {"OUT", 40.0f, 9.0f},
                                                   {"FAR", 70.0f, -1.0f},
                                                   {"EDGE", 40.0f, 24.0f}}};

bool write_display_picture(const std::filesystem::path& path, const rig_capture& capture) {
    std::vector<std::array<std::uint8_t, 3>> rgb;
    rgb.reserve(capture.final_picture.size());
    const auto byte_of = [](const float value) { return static_cast<std::uint8_t>(std::lround(255.0f * std::clamp(value, 0.0f, 1.0f))); };
    for (const glm::vec4& pixel : capture.final_picture) { rgb.push_back({byte_of(pixel.r), byte_of(pixel.g), byte_of(pixel.b)}); }
    return write_check_bmp(path, capture.final_width, capture.final_height, rgb);
}

bool write_picture(const std::filesystem::path& path, const std::vector<glm::vec4>& pixels, const int width, const int height) {
    std::vector<std::array<std::uint8_t, 3>> rgb;
    rgb.reserve(pixels.size());
    const auto byte_of = [](const float value) {
        return static_cast<std::uint8_t>(std::lround(255.0f * std::pow(std::clamp(value, 0.0f, 1.0f), 1.0f / 2.2f)));
    };
    for (const glm::vec4& pixel : pixels) { rgb.push_back({byte_of(pixel.r), byte_of(pixel.g), byte_of(pixel.b)}); }
    return write_check_bmp(path, width, height, rgb);
}

glm::vec2 seen_through(const glm::mat4& view_proj, const glm::vec3& at) {
    const glm::vec4 clip = view_proj * glm::vec4(at, 1.0f);
    return glm::vec2(clip.x, clip.y) / clip.w;
}

// Why the name drawn for `tag` over the figure standing at `foot` is wrong, empty when it is right.
std::string wrong_name(const overlay_grid& grid, const text_assets& text, const render_name_tag& tag, const glm::vec3& foot,
                       const glm::vec3& left, const glm::mat4& main_view_proj, const glm::mat4& zoomed_view_proj, const float aspect,
                       const float body_height, const float zoom) {
    const auto in_view = [&](const glm::vec2& at) { return glm::length(glm::vec2(at.x * aspect, at.y)) <= eyepiece_radius_share; };
    overlay_batch batch;
    batch.grid = grid;
    draw_name_tags(batch, text, {tag}, main_view_proj, zoom);
    const bool covered = in_view(seen_through(main_view_proj, tag.position));
    if (covered && !in_view(seen_through(zoomed_view_proj, tag.position))) {
        return batch.vertices.empty() ? "" : "drawn although the zoom throws it out of the view";
    }
    if (batch.vertices.empty()) {
        return "missing";
    }
    if (!covered) {
        overlay_batch plain;
        plain.grid = grid;
        draw_name_tags(plain, text, {tag}, main_view_proj, std::nullopt);
        const auto same = [](const overlay_vertex& a, const overlay_vertex& b) { return a.position == b.position; };
        return plain.vertices.size() == batch.vertices.size() &&
                std::equal(plain.vertices.begin(), plain.vertices.end(), batch.vertices.begin(), same)
            ? ""
            : "not where the main picture puts it";
    }
    glm::vec2 low(1e9f);
    glm::vec2 high(-1e9f);
    for (const overlay_vertex& v : batch.vertices) {
        low = glm::min(low, v.position);
        high = glm::max(high, v.position);
    }
    const glm::vec2 feet = seen_through(zoomed_view_proj, foot);
    const glm::vec2 head = seen_through(zoomed_view_proj, foot + glm::vec3(0.0f, body_height, 0.0f));
    const float half_width = std::abs(seen_through(zoomed_view_proj, foot + left * figure_half_width_meters).x - feet.x);
    const float middle = (low.x + high.x) * 0.5f;
    std::printf("  eyepiece name %-6s label x %.3f (figure %.3f +-%.3f) bottom %.3f (head %.3f)\n", tag.name.c_str(), middle, feet.x,
                half_width, low.y, head.y);
    const bool over_width = std::abs(middle - feet.x) <= half_width;
    const bool over_head = low.y >= head.y && low.y - head.y <= tag_over_head_tolerance;
    return over_width && over_head ? "" : "not over its zoomed figure";
}

// Names over figures 40 to 70 m ahead with the rangefinder up: each the HUD draws sits over its figure as the zoomed
// picture shows it, one the zoom throws out of the eyepiece's view is not drawn, one outside the view is where the main
// picture puts it. Writes the display picture with and without the rangefinder.
void check_names(picture_rig& rig, const check_course& course, const std::string& asset_root, const std::filesystem::path& out,
                 eyepiece_check_result& result) {
    const std::optional<text_assets> text = load_text_assets(asset_root);
    if (!text) {
        std::printf("  eyepiece names: text assets missing\n");
        ++result.failures;
        return;
    }
    const game_state& game = course.game;
    rig.set_conditions(noon_hour, false, shown_target(game.weather));
    const float eye_height = game.tuning.camera.walking_eye_height;
    const float zoom = game.tuning.rangefinder.magnification;
    const glm::vec3 eye = game.player.position + glm::vec3(0.0f, 1.7f, 0.0f);
    const glm::vec3 forward = yaw_direction(game.player.yaw);
    const glm::vec3 left = yaw_left(forward);
    rig_camera camera;
    camera.eye = eye;
    camera.target = eye + forward * 60.0f - glm::vec3(0.0f, 1.0f, 0.0f);
    camera.fov_degrees = fov_degrees;
    camera.clock_seconds = 3.0f;
    std::vector<glm::vec3> feet;
    for (std::size_t i = 0; i < tagged_figures.size(); ++i) {
        render_remote_avatar figure;
        figure.player_id = i + 1;
        figure.yaw = game.player.yaw + glm::pi<float>();
        figure.position = anchor_on_terrain(game.area, game.player.position + forward * tagged_figures[i].ahead_meters +
                                                           left * tagged_figures[i].left_meters);
        camera.figures.push_back(figure);
        camera.name_tags.push_back(render_name_tag{figure.position + glm::vec3(0.0f, tag_height_share * eye_height, 0.0f),
                                                   tagged_figures[i].name, player_relationship::unknown, {}});
        feet.push_back(figure.position);
    }
    for (const float magnification : {0.0f, zoom}) {
        camera.magnification = magnification;
        rig_capture frame;
        // A new pose's grass tiles are fetched over the first frames.
        for (int i = 0; i < 6; ++i) { frame = rig.capture(camera); }
        write_display_picture(out / (magnification > 0.0f ? "eyepiece_names_rangefinder.bmp" : "eyepiece_names_plain.bmp"), frame);
        ++result.pictures;
    }

    const picture_size& picture = rig.drawn_by().picture();
    const overlay_grid grid{picture.ui_width, picture.ui_height};
    const float aspect = static_cast<float>(picture.width) / static_cast<float>(picture.height);
    const glm::mat4 view = glm::lookAt(camera.eye, camera.target, glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::mat4 proj = glm::perspective(glm::radians(fov_degrees), aspect, 0.1f, 1000.0f);
    for (std::size_t i = 0; i < tagged_figures.size(); ++i) {
        const std::string wrong = wrong_name(grid, *text, camera.name_tags[i], feet[i], left, proj * view, zoomed_projection(proj, zoom) * view,
                                             aspect, figure_height_share * eye_height, zoom);
        if (!wrong.empty()) {
            std::printf("  eyepiece name %s: %s\n", tagged_figures[i].name, wrong.c_str());
            ++result.failures;
        }
    }
}
}

eyepiece_check_result check_eyepiece(const check_course& course, const game_content& content, const lighting_palette& palette,
                                     const std::string& asset_root, SDL_Window* window, const std::filesystem::path& out) {
    eyepiece_check_result result;
    picture_rig rig;
    if (!rig.init(window, course, content, palette, asset_root, check_window_height, check_lines)) { return result; }
    result.ran = true;
    const game_state& game = course.game;
    const glm::vec3 eye = game.player.position + glm::vec3(0.0f, 1.7f, 0.0f);
    const std::optional<glm::vec3> pond = largest_pond(rig.water());
    for (const condition& when : conditions) {
        rig.set_conditions(when.hour, when.winter, shown_target(game.weather));
        for (const bool ponds : {false, true}) {
            // The start looking four ways, then (with water) the pond from four banks, where the picture's middle
            // is water and its edge is not.
            for (int heading = 0; heading < (ponds && pond ? 2 * headings : headings); ++heading) {
                const glm::vec3 way = yaw_direction(game.player.yaw + glm::half_pi<float>() * static_cast<float>(heading));
                rig_camera camera;
                camera.eye = eye;
                camera.target = eye + way * 60.0f - glm::vec3(0.0f, 1.0f, 0.0f);
                if (heading >= headings) {
                    camera.eye = anchor_on_terrain(game.area, *pond - way * pond_distance_meters) + glm::vec3(0.0f, 1.7f, 0.0f);
                    camera.target = *pond;
                }
                camera.fov_degrees = fov_degrees;
                camera.clock_seconds = 3.0f;
                camera.wind = glm::vec2(wind_meters_per_second, 0.0f);
                camera.trees = true;
                camera.ponds = ponds;
                camera.magnification = rangefinder_magnification(game);
                rig_capture shaded;
                rig_capture trimmed;
                // A new pose's grass tiles are fetched over the first frames.
                rig.mask_eyepiece(false);
                for (int frame = 0; frame < 4; ++frame) { shaded = rig.capture(camera); }
                rig.mask_eyepiece(true);
                trimmed = rig.capture(camera);
                const std::string name = std::string(when.name) + (ponds ? "_ponds_" : "_dry_") + std::to_string(heading);
                ++result.pictures;
                if (shaded.eyepiece.empty() || shaded.eyepiece != trimmed.eyepiece) {
                    std::size_t differing = 0;
                    for (std::size_t i = 0; i < std::min(shaded.eyepiece.size(), trimmed.eyepiece.size()); ++i) {
                        differing += shaded.eyepiece[i] != trimmed.eyepiece[i] ? 1U : 0U;
                    }
                    std::printf("  eyepiece %s: %zu pixels differ\n", name.c_str(), differing);
                    ++result.failures;
                    write_picture(out / ("eyepiece_" + name + "_shaded.bmp"), shaded.eyepiece, shaded.scene_width, shaded.scene_height);
                    write_picture(out / ("eyepiece_" + name + "_trimmed.bmp"), trimmed.eyepiece, trimmed.scene_width, trimmed.scene_height);
                }
            }
        }
    }
    check_names(rig, course, asset_root, out, result);
    rig.shutdown();
    return result;
}
