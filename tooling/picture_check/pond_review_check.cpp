#include "pond_review_check.h"

#include "picture_rig.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

#include <glm/geometric.hpp>

namespace {
constexpr int review_lines = 360;
constexpr int review_window_height = 1080;
constexpr float fov_degrees = 60.0f;
constexpr std::size_t most_ponds = 2;
constexpr int banks_per_pond = 4;
constexpr float bank_distance = 3.0f;  // metres outside the outline the golfer stands
constexpr float eye_height = 1.7f;

struct review_case {
    const char* name;
    float cloud;
    float wind;  // m/s
};

const std::array<review_case, 2> cases{{{"overcast", 1.0f, 3.0f}, {"calm", 0.0f, 0.0f}}};

struct review_view {
    std::string name;
    rig_camera camera;
};

// The outline point furthest from the pond's centre along `direction`.
glm::vec2 bank_point(const material_zone& pond, const glm::vec2& direction) {
    const glm::vec2 centre(pond.center.x, pond.center.z);
    return *std::max_element(pond.outline.begin(), pond.outline.end(), [&](const glm::vec2& a, const glm::vec2& b) {
        return glm::dot(a - centre, direction) < glm::dot(b - centre, direction);
    });
}

// The window's picture is already display-encoded.
std::vector<std::array<std::uint8_t, 3>> display_bytes(const std::vector<glm::vec4>& pixels) {
    std::vector<std::array<std::uint8_t, 3>> rgb;
    rgb.reserve(pixels.size());
    const auto byte_of = [](const float value) { return static_cast<std::uint8_t>(std::lround(255.0f * std::clamp(value, 0.0f, 1.0f))); };
    for (const glm::vec4& pixel : pixels) { rgb.push_back({byte_of(pixel.r), byte_of(pixel.g), byte_of(pixel.b)}); }
    return rgb;
}

std::vector<review_view> views_of(const game_state& game) {
    std::vector<const material_zone*> ponds;
    for (const material_zone& zone : game.area.zones) {
        if (zone.type == material_zone_type::water && zone.outline.size() >= 3U) { ponds.push_back(&zone); }
    }
    std::sort(ponds.begin(), ponds.end(), [](const material_zone* a, const material_zone* b) { return zone_area(*a) > zone_area(*b); });
    ponds.resize(std::min(ponds.size(), most_ponds));
    std::vector<review_view> views;
    for (std::size_t p = 0; p < ponds.size(); ++p) {
        for (int bank = 0; bank < banks_per_pond; ++bank) {
            const float turn = 6.2831853f * (static_cast<float>(bank) + 0.125f) / static_cast<float>(banks_per_pond);
            const glm::vec2 direction(std::cos(turn), std::sin(turn));
            const glm::vec2 stand = bank_point(*ponds[p], direction) + direction * bank_distance;
            const glm::vec2 far_bank = bank_point(*ponds[p], -direction) - direction * 1.5f;
            rig_camera camera;
            camera.eye = anchor_on_terrain(game.area, glm::vec3(stand.x, 0.0f, stand.y)) + world_up * eye_height;
            const glm::vec3 across = anchor_on_terrain(game.area, glm::vec3(far_bank.x, 0.0f, far_bank.y));
            camera.target = across;
            camera.fov_degrees = fov_degrees;
            camera.clock_seconds = 3.0f;
            camera.trees = true;
            camera.ponds = true;
            const glm::vec3 side = yaw_left(safe_normalize(horizontal(across - camera.eye), glm::vec3(0.0f, 0.0f, 1.0f)));
            for (int i = 0; i < 3; ++i) {
                render_remote_avatar figure;
                figure.player_id = static_cast<std::uint64_t>(i + 1);
                figure.position = anchor_on_terrain(game.area, across + side * (2.5f * static_cast<float>(i - 1)));
                figure.yaw = yaw_towards(figure.position, camera.eye);
                figure.bag_model = "golf_bag";
                camera.figures.push_back(figure);
            }
            views.push_back({"pond" + std::to_string(p + 1) + "_bank" + std::to_string(bank + 1), camera});
        }
    }
    return views;
}
}

bool run_pond_review(const check_course& course, const game_content& content, const lighting_palette& palette,
                     const std::string& asset_root, SDL_Window* window, const pond_review_options& options) {
    std::error_code made;
    std::filesystem::create_directories(options.out, made);
    const std::vector<review_view> views = views_of(course.game);
    std::printf("  pond review %s%s%s: %zu views\n", options.label.c_str(), options.against.empty() ? "" : " against ",
                options.against.c_str(), views.size());
    if (views.empty()) { return true; }
    picture_rig rig;
    if (!rig.init(window, course, content, palette, asset_root, review_window_height, review_lines)) { return false; }
    bool ok = true;
    for (const review_case& weather : cases) {
        shown_weather shown;
        shown.cloud = weather.cloud;
        rig.set_conditions(13.0f, false, shown);
        for (review_view view : views) {
            view.camera.wind = glm::vec2(0.8f, 0.6f) * weather.wind;
            rig_capture capture;
            // A new pose's grass tiles are fetched over the first frames.
            for (int frame = 0; frame < 4; ++frame) { capture = rig.capture(view.camera); }
            if (capture.scene.empty()) {
                ok = false;
                continue;
            }
            const std::string name = view.name + "_" + weather.name;
            const std::filesystem::path stem = options.out / (options.label + "_" + name);
            const std::vector<float> values = scene_floats(capture.scene);
            ok = write_float_file(stem.string() + "_scene.f32", values) && ok;
            ok = write_scene_bmp(stem.string() + "_scene.bmp", capture.scene, capture.scene_width, capture.scene_height) && ok;
            ok = write_check_bmp(stem.string() + "_tv.bmp", capture.final_width, capture.final_height, display_bytes(capture.final_picture)) && ok;
            if (!options.against.empty()) {
                ok = compare_floats(name, values, read_float_file(options.out / (options.against + "_" + name + "_scene.f32"))) && ok;
            }
        }
    }
    rig.shutdown();
    return ok;
}
