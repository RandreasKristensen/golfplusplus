#include "grass_pond_check.h"

#include "core/sky_frame.h"
#include "renderer/gl_loader.h"
#include "renderer/gl_timer.h"
#include "renderer/grass_renderer.h"
#include "renderer/lighting_uniforms.h"
#include "renderer/shadow_map_pass.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {
constexpr int picture_width = 900;
constexpr int picture_height = 600;
constexpr int shadow_unit = 4;
constexpr std::size_t most_ponds = 4;
constexpr int banks_per_pond = 4;
// How far outside the outline the eye stands, and how high above the ground.
constexpr float bank_distance = 3.0f;
constexpr float eye_heights[] = {1.7f, 6.0f};
constexpr int mark_radius = 2;
// Slack for float rounding of a root's position.
constexpr float distance_slack = 0.002f;

std::vector<const material_zone*> ponds_of(const play_area& area) {
    std::vector<const material_zone*> ponds;
    for (const material_zone& zone : area.zones) {
        if (zone.type == material_zone_type::water && zone.outline.size() >= 3U) { ponds.push_back(&zone); }
    }
    return ponds;
}

// The outline point furthest from the pond's centre along `direction`.
glm::vec2 bank_point(const material_zone& pond, const glm::vec2& direction) {
    const glm::vec2 centre(pond.center.x, pond.center.z);
    return *std::max_element(pond.outline.begin(), pond.outline.end(), [&](const glm::vec2& a, const glm::vec2& b) {
        return glm::dot(a - centre, direction) < glm::dot(b - centre, direction);
    });
}

// Whether a blade rooted at `root` is in a pond or could lean over one: its
// distance to some outline is under `reach`.
bool wet_root(const std::vector<const material_zone*>& ponds, const play_area& area, const glm::vec3& root, const float reach) {
    if (water_level_at(area, root)) { return true; }
    return std::any_of(ponds.begin(), ponds.end(), [&](const material_zone* pond) {
        const glm::vec2 apart = glm::abs(glm::vec2(root.x, root.z) - glm::vec2(pond->center.x, pond->center.z));
        return apart.x <= pond->half_size.x + reach && apart.y <= pond->half_size.y + reach &&
               zone_edge_distance(*pond, root) < reach - distance_slack;
    });
}
}

grass_check_result check_grass_pond_views(const check_course& course, const lighting_palette& palette, const std::string& root,
                                          const std::filesystem::path& out) {
    grass_check_result result;
    const play_area& area = course.game.area;
    const std::vector<const material_zone*> ponds = ponds_of(area);
    if (ponds.empty()) {
        result.ran = true;
        return result;
    }
    // The views are across the largest ponds.
    std::vector<const material_zone*> viewed = ponds;
    std::sort(viewed.begin(), viewed.end(), [](const material_zone* a, const material_zone* b) { return zone_area(*a) > zone_area(*b); });
    viewed.resize(std::min(viewed.size(), most_ponds));

    grass_renderer roots;
    lighting_uniforms lighting;
    shadow_map_pass shadows;
    framebuffer picture;
    gl_timer_pool timers;
    timers.init();
    const auto path = [&](const char* name) { return check_shader_path(root, name); };
    if (!roots.init(path("grass_blade.vert"), path("grass_blade.frag"), "#define GRASS_DEBUG_ROOTS\n") || !lighting.init() ||
        !shadows.init(path("shadow_map.vert"), path("shadow_map.frag"), palette.shadows) ||
        !picture.init(picture_width, picture_height, {framebuffer_color::exact, framebuffer_depth::drawn, false, false})) {
        std::fprintf(stderr, "grass pond check: cannot set up GL\n");
        return result;
    }
    // The furthest a blade of the widest ring leans from its root.
    const float reach = grass_blade_reach(palette.grass, std::ldexp(1.0f, std::max(1, static_cast<int>(std::lround(palette.grass.rings))) - 1));
    sky_controls sky;
    sky.pinned_hour = 12.0f;
    const render_lighting light = make_render_lighting(course.game, palette, sky, 0);
    long long worst = 0;
    long long roots_seen = 0;
    for (const material_zone* pond : viewed) {
        const glm::vec2 centre(pond->center.x, pond->center.z);
        const glm::vec3 target = anchor_on_terrain(area, glm::vec3(centre.x, 0.0f, centre.y));
        for (int bank = 0; bank < banks_per_pond; ++bank) {
            const float turn = 6.2831853f * (static_cast<float>(bank) + 0.125f) / static_cast<float>(banks_per_pond);
            const glm::vec2 direction(std::cos(turn), std::sin(turn));
            const glm::vec2 stand = bank_point(*pond, direction) + direction * bank_distance;
            for (const float height : eye_heights) {
                const glm::vec3 eye = anchor_on_terrain(area, glm::vec3(stand.x, 0.0f, stand.y)) + glm::vec3(0.0f, height, 0.0f);
                const glm::mat4 view_proj = glm::perspective(glm::radians(60.0f), 1.5f, 0.1f, 300.0f) *
                                            glm::lookAt(eye, target, glm::vec3(0.0f, 1.0f, 0.0f));
                scene_haze haze;
                haze.eye = eye;
                haze.full_distance = 1.0e5f;
                lighting.upload(light, haze, {}, nullptr);
                const grass_frame frame{&course.grass, view_proj, eye, palette.colors.ground.rough, {}, 7.0f, picture_height, {}};
                timers.begin_frame(nullptr);
                picture.bind();
                glViewport(0, 0, picture_width, picture_height);
                glEnable(GL_DEPTH_TEST);
                glDisable(GL_CULL_FACE);
                glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                roots.draw(frame, palette.grass, shadows, shadow_unit, timers, nullptr);
                const std::vector<glm::vec4> pixels = read_colors(picture, picture_width, picture_height);

                std::vector<std::array<std::uint8_t, 3>> look(pixels.size(), std::array<std::uint8_t, 3>{20, 20, 20});
                std::vector<std::size_t> wet;
                for (std::size_t i = 0; i < pixels.size(); ++i) {
                    if (pixels[i].a < 0.5f) { continue; }
                    ++roots_seen;
                    look[i] = {40, 160, 40};
                    if (wet_root(ponds, area, glm::vec3(pixels[i].x, 0.0f, pixels[i].z), reach)) { wet.push_back(i); }
                }
                for (const std::size_t i : wet) {
                    const int x = static_cast<int>(i % picture_width);
                    const int y = static_cast<int>(i / picture_width);
                    for (int dy = std::max(0, y - mark_radius); dy <= std::min(picture_height - 1, y + mark_radius); ++dy) {
                        for (int dx = std::max(0, x - mark_radius); dx <= std::min(picture_width - 1, x + mark_radius); ++dx) {
                            look[static_cast<std::size_t>(dy * picture_width + dx)] = {255, 0, 0};
                        }
                    }
                }
                ++result.pictures;
                result.wrong_pixels += static_cast<long long>(wet.size());
                if (static_cast<long long>(wet.size()) > worst) {
                    worst = static_cast<long long>(wet.size());
                    write_check_bmp(out / "grass_pond_roots.bmp", picture_width, picture_height, look);
                    std::printf("  %zu roots in or within reach of water, seen from the bank at (%.1f, %.1f), eye %.1f m up, pond at (%.1f, %.1f)\n",
                                wet.size(), stand.x, stand.y, height, centre.x, centre.y);
                }
            }
        }
    }
    result.blade_pixels = roots_seen;
    std::printf("  pond views: %d pictures of %zu ponds, %lld root pixels, %lld in or within %.3f m of water\n", result.pictures,
                viewed.size(), roots_seen, result.wrong_pixels, static_cast<double>(reach));
    framebuffer::bind_default();
    roots.shutdown();
    lighting.shutdown();
    shadows.shutdown();
    picture.shutdown();
    timers.shutdown();
    result.ran = true;
    return result;
}
