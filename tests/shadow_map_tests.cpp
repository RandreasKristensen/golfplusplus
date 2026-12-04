#include "doctest.h"

#include "renderer/caster_motion.h"
#include "renderer/flagstick_shadow.h"
#include "renderer/shadow_map_fit.h"
#include "renderer/world_marker_batch.h"

#include "test_support.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>

namespace {
constexpr float extent = 160.0f;
constexpr int resolution = 1024;

const glm::vec3 low_sun = glm::normalize(glm::vec3(-0.8f, 0.25f, 0.4f));

// Where `world` lands on the map, in texels across, and its depth 0..1.
glm::vec3 on_map(const shadow_map_fit& fit, const glm::vec3& world) {
    const glm::vec4 clip = fit.view_proj * glm::vec4(world, 1.0f);
    return glm::vec3((clip.x * 0.5f + 0.5f) * resolution, (clip.y * 0.5f + 0.5f) * resolution, clip.z * 0.5f + 0.5f);
}

float fraction(const float value) {
    return value - std::floor(value);
}
}

TEST_CASE("the shadow map looks down the sun centred on the camera position") {
    const glm::vec3 eye(10.0f, 3.0f, 20.0f);
    const shadow_map_fit fit = fit_shadow_map(low_sun, eye, extent, resolution);
    const glm::vec3 middle = on_map(fit, eye);
    CHECK(std::abs(middle.x - resolution * 0.5f) <= 1.0f);
    CHECK(std::abs(middle.y - resolution * 0.5f) <= 1.0f);
    CHECK(near(middle.z, 0.5f, 0.001f));

    // A tree's crown up the sun from a spot shades exactly that spot, and is
    // nearer the sun in depth.
    const glm::vec3 spot = eye + glm::vec3(5.0f, -3.0f, -30.0f);
    const glm::vec3 crown = on_map(fit, spot + low_sun * 12.0f);
    const glm::vec3 ground = on_map(fit, spot);
    CHECK(near(crown.x, ground.x, 0.01f));
    CHECK(near(crown.y, ground.y, 0.01f));
    CHECK(crown.z < ground.z);

    // The camera's own spot is on the map, well inside its edge.
    const glm::vec3 under_eye = on_map(fit, eye);
    CHECK(under_eye.x > 0.0f);
    CHECK(under_eye.x < resolution);
    CHECK(under_eye.y > 0.0f);
    CHECK(under_eye.y < resolution);
    CHECK(fit.depth_range > extent);
}

TEST_CASE("the shadow map's texels stay put on the ground as the camera moves") {
    const glm::vec3 fixed(37.3f, 1.2f, -54.9f);
    const shadow_map_fit first = fit_shadow_map(low_sun, glm::vec3(0.0f, 2.0f, 0.0f), extent, resolution);
    const glm::vec3 reference = on_map(first, fixed);
    for (const float step : {0.013f, 0.051f, 0.37f, 1.9f, 7.77f}) {
        const glm::vec3 eye(step, 2.0f + step * 0.1f, -step * 2.0f);
        const glm::vec3 moved = on_map(fit_shadow_map(low_sun, eye, extent, resolution), fixed);
        // Whole texels only: the same place within its texel.
        CHECK(std::abs(fraction(moved.x - reference.x + 0.5f) - 0.5f) < 0.01f);
        CHECK(std::abs(fraction(moved.y - reference.y + 0.5f) - 0.5f) < 0.01f);
    }
}

TEST_CASE("the shadow map's light stays well defined with the sun overhead") {
    for (const glm::vec3& sun : {glm::vec3(0.0f, 1.0f, 0.0f), glm::normalize(glm::vec3(0.0001f, 1.0f, 0.0f))}) {
        const glm::mat3 rotation = shadow_light_rotation(sun);
        CHECK(near(rotation * sun, glm::vec3(0.0f, 0.0f, 1.0f), 0.0001f));
        CHECK(near(glm::length(rotation * glm::vec3(1.0f, 0.0f, 0.0f)), 1.0f, 0.0001f));
        const glm::vec3 middle =
            on_map(fit_shadow_map(sun, glm::vec3(0.0f), extent, resolution), glm::vec3(0.0f));
        CHECK(std::isfinite(middle.x));
        CHECK(std::abs(middle.x - resolution * 0.5f) <= 1.0f);
    }
}

TEST_CASE("panning the camera changes screen position without moving a world's shadow lookup") {
    const glm::vec3 eye(10.0f, 3.0f, 20.0f);
    const glm::vec3 spot = eye + glm::vec3(0.0f, 0.0f, -55.0f);
    const glm::vec3 reference = on_map(fit_shadow_map(low_sun, eye, extent, resolution), spot);
    const glm::mat4 projection = glm::perspective(glm::radians(70.0f), 1.0f, 0.1f, 500.0f);
    float previous_x = 2.0f;
    for (const float yaw : {-20.0f, 0.0f, 20.0f}) {
        const float angle = glm::radians(yaw);
        const glm::vec3 forward(std::sin(angle), 0.0f, -std::cos(angle));
        const glm::mat4 view_proj = projection * glm::lookAt(eye, eye + forward, glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::vec4 clip = view_proj * glm::vec4(spot, 1.0f);
        const glm::vec3 screen = glm::vec3(clip) / clip.w;
        CHECK(std::abs(screen.x) < 1.0f);
        CHECK(screen.x < previous_x);
        previous_x = screen.x;
        // Follow this same visible patch through each view, including its depth.
        const glm::vec4 world = glm::inverse(view_proj) * glm::vec4(screen, 1.0f);
        const shadow_map_fit fit = fit_shadow_map(low_sun, eye, extent, resolution);
        CHECK(near(on_map(fit, glm::vec3(world) / world.w), reference, 0.1f));
    }
}

TEST_CASE("a held shadow map is the same map while the camera stays on its texel and within an extent of its depth") {
    const glm::vec3 eye(10.0f, 3.0f, 20.0f);
    const shadow_map_fit held = fit_shadow_map(low_sun, eye, extent, resolution);
    const float texel = extent / resolution;
    // A step of a hundredth of a texel across the sun keeps the corner; a texel or more moves it.
    const glm::mat3 light = shadow_light_rotation(low_sun);
    const glm::vec3 across = glm::transpose(light) * glm::vec3(1.0f, 0.0f, 0.0f);
    const glm::vec3 along = glm::transpose(light) * glm::vec3(0.0f, 0.0f, 1.0f);
    CHECK(fit_shadow_map(low_sun, eye + across * texel * 0.001f, extent, resolution).corner == held.corner);
    CHECK(fit_shadow_map(low_sun, eye + across * texel * 2.0f, extent, resolution).corner != held.corner);
    // Moving along the sun only slides the depth.
    const shadow_map_fit slid = fit_shadow_map(low_sun, eye + along * 30.0f, extent, resolution);
    CHECK(slid.corner == held.corner);
    CHECK(near(slid.depth_middle - held.depth_middle, 30.0f, 0.01f));
}

TEST_CASE("held casters count as unmoved until one has strayed past the tolerance from where it was drawn") {
    const std::vector<glm::vec3> drawn{{0.0f, 0.0f, 0.0f}, {5.0f, 1.0f, 2.0f}, {-3.0f, 2.0f, 8.0f}};
    caster_motion held;
    const auto list = [](const std::vector<glm::vec3>& positions) {
        return [&positions](const auto& visit) {
            for (const glm::vec3& position : positions) { visit(position); }
        };
    };
    CHECK(!held.within(list(drawn), 0.1f));
    held.hold(list(drawn));
    CHECK(held.within(list(drawn), 0.0f));
    std::vector<glm::vec3> flutter = drawn;
    flutter[1].x += 0.09f;
    CHECK(held.within(list(flutter), 0.1f));
    // Slow drift is measured against the drawn place, not the last frame's.
    flutter[1].x += 0.09f;
    CHECK(!held.within(list(flutter), 0.1f));
    // A figure gone or added is a different list.
    CHECK(!held.within(list({drawn.begin(), drawn.begin() + 2}), 0.1f));
    std::vector<glm::vec3> more = drawn;
    more.push_back({1.0f, 1.0f, 1.0f});
    CHECK(!held.within(list(more), 0.1f));
    held.forget();
    CHECK(!held.within(list(drawn), 0.1f));
}

TEST_CASE("the map's coordinates map back to the world they were taken from") {
    for (const glm::vec3& sun : {low_sun, glm::normalize(glm::vec3(0.4f, 0.8f, 0.3f)), glm::vec3(0.0f, 1.0f, 0.0f)}) {
        for (const glm::vec3& eye : {glm::vec3(10.0f, 3.0f, 20.0f), glm::vec3(-3200.0f, 41.0f, 1900.0f)}) {
            const shadow_map_fit fit = fit_shadow_map(sun, eye, extent, resolution);
            for (const glm::vec3& offset : {glm::vec3(0.0f), glm::vec3(31.0f, -4.0f, -52.0f), glm::vec3(-70.0f, 9.0f, 66.0f)}) {
                const glm::vec3 world = eye + offset;
                const glm::vec4 clip = fit.view_proj * glm::vec4(world, 1.0f);
                const glm::vec3 coords = glm::vec3(clip) * 0.5f + 0.5f;
                CHECK(near(glm::vec3(fit.world_from_map * glm::vec4(coords, 1.0f)), world, 0.002f));
            }
        }
    }
}

namespace {
constexpr float pole_radius = 0.00635f;
constexpr float pole_height = 2.13f;
const float eye_distances[] = {2.0f, 5.0f, 30.0f, 60.0f, 100.0f, 250.0f};

glm::vec3 sun_at(const float elevation_degrees, const float azimuth_degrees) {
    const float up = glm::radians(elevation_degrees);
    const float around = glm::radians(azimuth_degrees);
    return glm::vec3(std::cos(up) * std::cos(around), std::sin(up), std::cos(up) * std::sin(around));
}

// Poles standing where a course's pins might: off the grid, at different heights above sea level.
std::vector<glm::vec3> pole_feet() {
    std::vector<glm::vec3> feet;
    for (int i = 0; i < 12; ++i) {
        const float step = static_cast<float>(i);
        feet.emplace_back(-20.0f + step * 3.7173f + 0.013f * step * step, 0.3f * step - 1.0f, -8.0f + step * 1.918f);
    }
    return feet;
}

// What one pass sees of the ground at a pole's foot: a 360-line, 60 degree picture from `eye` looking at `target`.
struct ground_picture {
    static constexpr int width = 640;
    static constexpr int height = 360;
    glm::mat4 view_proj;
    glm::mat4 inverse;
    float ground = 0.0f;

    ground_picture(const glm::vec3& eye, const glm::vec3& target, const float ground_height)
        : view_proj(glm::perspective(glm::radians(60.0f), static_cast<float>(width) / static_cast<float>(height), 0.1f, 2000.0f) *
                    glm::lookAt(eye, target, glm::vec3(0.0f, 1.0f, 0.0f))),
          inverse(glm::inverse(view_proj)),
          ground(ground_height) {}

    // The ground under the centre of pixel (x, y): none above the horizon.
    bool at(const int x, const int y, glm::vec3& world) const {
        const glm::vec2 ndc((static_cast<float>(x) + 0.5f) / width * 2.0f - 1.0f, 1.0f - (static_cast<float>(y) + 0.5f) / height * 2.0f);
        const glm::vec4 near_end = inverse * glm::vec4(ndc, -1.0f, 1.0f);
        const glm::vec4 far_end = inverse * glm::vec4(ndc, 1.0f, 1.0f);
        const glm::vec3 from = glm::vec3(near_end) / near_end.w;
        const glm::vec3 way = glm::vec3(far_end) / far_end.w - from;
        if (way.y > -1.0e-5f) {
            return false;
        }
        world = from + way * ((ground - from.y) / way.y);
        return true;
    }
    // Where a point lands, in pixels.
    glm::ivec2 pixel_of(const glm::vec3& world) const {
        const glm::vec4 clip = view_proj * glm::vec4(world, 1.0f);
        return glm::ivec2(static_cast<int>(std::floor((clip.x / clip.w * 0.5f + 0.5f) * width)),
                          static_cast<int>(std::floor((1.0f - (clip.y / clip.w * 0.5f + 0.5f)) * height)));
    }
    // The pole's shadow on pixel (x, y): the pixel's own footprint on the ground sets how wide it is.
    float cover(const flagstick_shadow_block& block, const glm::vec3& sun, const int x, const int y) const {
        glm::vec3 here;
        glm::vec3 beside;
        glm::vec3 above;
        if (!at(x, y, here) || !at(x + 1, y, beside) || !at(x, y + 1, above)) {
            return 0.0f;
        }
        return flagstick_shadow_cover(block, beside - here, above - here, sun, here);
    }
};
}

TEST_CASE("every standing flagstick of an area is among the poles shaded by, whatever its distance from the eye") {
    std::vector<glm::vec3> pins;
    std::vector<float> heights;
    for (int hole = 0; hole < 18; ++hole) {
        const float step = static_cast<float>(hole);
        pins.emplace_back(step * 53.1f - 120.0f, 0.4f * step, 410.0f * std::sin(step * 0.7f));
        heights.push_back(hole % 5 == 0 ? 2.4f : 2.13f);
    }
    const std::vector<glm::vec3> flag_out = {pins[7]};
    world_marker_scene scene;
    scene.show_hole = true;
    scene.pin_position = pins[0];
    const std::vector<glm::vec3> others(pins.begin() + 1, pins.end());
    const std::vector<float> other_heights(heights.begin() + 1, heights.end());
    scene.pin_markers = &others;
    scene.pin_marker_heights = &other_heights;
    scene.flags_out = &flag_out;
    scene.pin_visual_height_meters = heights[0];
    scene.flagstick_radius_meters = pole_radius;
    std::vector<shadow_flagstick> first;
    for (const float distance : eye_distances) {
        scene.camera_position = pins[0] + glm::vec3(distance, 1.7f, 0.0f);
        const std::vector<shadow_flagstick> standing = standing_flagsticks(scene);
        const flagstick_shadow_block block = make_flagstick_shadow_block(standing, pole_radius);
        // Every pin but the one with its flag out, and the same list however far the eye stands.
        REQUIRE(standing.size() == pins.size() - 1U);
        CHECK(static_cast<std::size_t>(block.header.x) == pins.size() - 1U);
        if (first.empty()) { first = standing; }
        CHECK(standing == first);
        for (std::size_t hole = 0; hole < pins.size(); ++hole) {
            const auto held = std::find_if(standing.begin(), standing.end(), [&](const shadow_flagstick& pole) { return pole.foot == pins[hole]; });
            CHECK((held != standing.end()) == (hole != 7));
            if (held != standing.end()) { CHECK(held->height == heights[hole]); }
        }
    }
    // More than the block holds are cut, not wrapped.
    const std::vector<shadow_flagstick> many(static_cast<std::size_t>(max_shadow_flagsticks) + 3U, shadow_flagstick{glm::vec3(1.0f), 2.0f});
    CHECK(static_cast<int>(make_flagstick_shadow_block(many, pole_radius).header.x) == max_shadow_flagsticks);
}

TEST_CASE("a pole's shadow lies away from the sun, as wide as a pixel across it, whatever the pixel is across the shadow") {
    for (const glm::vec3& sun : {sun_at(45.0f, 0.0f), sun_at(45.0f, 137.0f), sun_at(22.0f, 250.0f)}) {
        const glm::vec3 shade = -glm::normalize(glm::vec3(sun.x, 0.0f, sun.z));
        const glm::vec3 across = flagstick_shadow_across(sun);
        CHECK(near(glm::abs(across), glm::abs(glm::normalize(glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), shade))), 0.0001f));
        CHECK(near(glm::dot(across, shade), 0.0f, 0.0001f));
        // The shadow of a point this high on the pole falls this far along the ground.
        const float level_per_height = std::sqrt(1.0f - sun.y * sun.y) / sun.y;
        for (const glm::vec3& foot : pole_feet()) {
            const flagstick_shadow_block block = make_flagstick_shadow_block({shadow_flagstick{foot, pole_height}}, pole_radius);
            // A pixel finer than the pole, about the pole, and wider and wider than it, down to a grazing view's.
            for (const float pixel : {0.0f, 0.002f, 0.012f, 0.05f, 0.4f, 3.0f}) {
                const float half_width = std::max(pole_radius, 0.5f * pixel);
                const float soft = 0.5f * pixel;
                // One pixel square on the ground, as wide across the shadow as along it.
                const glm::vec3 pixel_dx = across * pixel;
                const glm::vec3 pixel_dy = shade * pixel;
                for (const float height_share : {0.25f, 0.5f, 0.9f}) {
                    // On the ground at the pole's foot, and on ground a metre lower down the slope.
                    for (const float drop : {0.0f, 1.0f}) {
                        const float reach = level_per_height * (height_share * pole_height + drop);
                        const glm::vec3 on_line = foot + shade * reach - glm::vec3(0.0f, drop, 0.0f);
                        const auto cover = [&](const glm::vec3& at) { return flagstick_shadow_cover(block, pixel_dx, pixel_dy, sun, at); };
                        CHECK(cover(on_line) == 1.0f);
                        // Full through the middle of the shadow, half way out of it at its half-width, none a pixel past.
                        CHECK(cover(on_line + across * (half_width - soft) * 0.9f) >= 0.99f);
                        if (pixel > 0.0f) {
                            CHECK(near(cover(on_line + across * half_width), 0.5f, 0.03f));
                            CHECK(near(cover(on_line - across * half_width), 0.5f, 0.03f));
                        }
                        CHECK(cover(on_line + across * (half_width + soft + 0.0001f)) == 0.0f);
                        CHECK(cover(on_line - across * (half_width + soft + 0.0001f)) == 0.0f);
                        // The same ground on the sun's side of the pole is lit, once clear of the pole's own width.
                        const glm::vec3 mirror = foot - shade * reach - glm::vec3(0.0f, drop, 0.0f);
                        if (reach > half_width + soft + 0.01f) {
                            CHECK(cover(mirror) == 0.0f);
                        }
                    }
                }
                // Past the pole's tip the shadow ends.
                CHECK(flagstick_shadow_cover(block, pixel_dx, pixel_dy, sun, foot + shade * (level_per_height * pole_height * 1.5f + 4.0f * half_width + 0.1f)) == 0.0f);
                // The pole's own surface and axis are never in its shadow.
                CHECK(flagstick_shadow_cover(block, pixel_dx, pixel_dy, sun, foot + glm::vec3(0.9f * pole_radius, 0.5f * pole_height, 0.0f)) == 0.0f);
                CHECK(flagstick_shadow_cover(block, pixel_dx, pixel_dy, sun, foot + glm::vec3(0.0f, 0.5f * pole_height, 0.0f)) == 0.0f);
            }
        }
    }
}

TEST_CASE("a pole's shadow is a pixel thick in every picture, from every bearing and distance, with no gap along it") {
    for (const glm::vec3& sun : {sun_at(45.0f, 0.0f), sun_at(30.0f, 200.0f)}) {
        const glm::vec3 shade = -glm::normalize(glm::vec3(sun.x, 0.0f, sun.z));
        const glm::vec3 across = flagstick_shadow_across(sun);
        const float level_per_height = std::sqrt(1.0f - sun.y * sun.y) / sun.y;
        const std::vector<glm::vec3> feet = pole_feet();
        for (std::size_t n = 0; n < feet.size(); n += 5) {
            const glm::vec3 foot = feet[n];
            const flagstick_shadow_block block = make_flagstick_shadow_block({shadow_flagstick{foot, pole_height}}, pole_radius);
            const glm::vec3 middle = foot + shade * (0.5f * level_per_height * pole_height);
            // Looking along the shadow and against it, across it from either side, and slantwise.
            for (const float bearing : {0.0f, 45.0f, 90.0f, 180.0f, 270.0f, 330.0f}) {
                const glm::vec3 from_foot(std::cos(glm::radians(bearing)), 0.0f, std::sin(glm::radians(bearing)));
                const glm::vec3 way = from_foot.x * shade + from_foot.z * across;
                for (const float distance : eye_distances) {
                    const glm::vec3 eye = foot + way * distance + glm::vec3(0.0f, 1.7f, 0.0f);
                    const ground_picture picture(eye, middle, foot.y);
                    // Walking down the shadow's line, every step of it has a pixel at it or beside it that it shades.
                    float least = 1.0f;
                    for (int step = 0; step <= 16; ++step) {
                        const float share = 0.1f + 0.8f * static_cast<float>(step) / 16.0f;
                        const glm::ivec2 pixel = picture.pixel_of(foot + shade * (share * level_per_height * pole_height));
                        float most = 0.0f;
                        for (int y = pixel.y - 1; y <= pixel.y + 1; ++y) {
                            for (int x = pixel.x - 1; x <= pixel.x + 1; ++x) { most = std::max(most, picture.cover(block, sun, x, y)); }
                        }
                        least = std::min(least, most);
                    }
                    // Never lost, and where the view crosses the shadow, a solid line.
                    CHECK(least > 0.05f);
                    if (bearing == 90.0f || bearing == 270.0f) { CHECK(least >= 0.3f); }
                    // A pixel the shadow touches lies within a pixel of it: the shadow is on the ground around its plane
                    // alone, and the sun's side of the pole is lit.
                    int strays = 0;
                    const glm::ivec2 centre = picture.pixel_of(middle);
                    for (int y = centre.y - 8; y <= centre.y + 8; ++y) {
                        for (int x = centre.x - 8; x <= centre.x + 8; ++x) {
                            glm::vec3 here;
                            glm::vec3 beside;
                            glm::vec3 above;
                            if (!picture.at(x, y, here) || !picture.at(x + 1, y, beside) || !picture.at(x, y + 1, above)) { continue; }
                            const float reach = pole_radius + glm::length(beside - here) + glm::length(above - here);
                            if (picture.cover(block, sun, x, y) > 0.0f &&
                                (std::abs(glm::dot(here - foot, across)) > reach + 0.0001f || glm::dot(here - foot, shade) < -reach - 0.0001f)) {
                                ++strays;
                            }
                        }
                    }
                    CHECK(strays == 0);
                }
            }
        }
    }
}

TEST_CASE("no pole shadow with the sun below the horizon or with no poles") {
    const flagstick_shadow_block block = make_flagstick_shadow_block({shadow_flagstick{glm::vec3(0.0f), pole_height}}, pole_radius);
    const glm::vec3 dx(0.01f, 0.0f, 0.0f);
    const glm::vec3 dy(0.0f, 0.0f, 0.01f);
    CHECK(flagstick_shadow_cover(block, dx, dy, sun_at(-5.0f, 0.0f), glm::vec3(-1.0f, 0.0f, 0.0f)) == 0.0f);
    CHECK(flagstick_shadow_cover(make_flagstick_shadow_block({}, pole_radius), dx, dy, sun_at(45.0f, 0.0f), glm::vec3(-1.0f, 0.0f, 0.0f)) == 0.0f);
}
