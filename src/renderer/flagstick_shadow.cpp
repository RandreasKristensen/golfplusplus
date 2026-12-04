#include "renderer/flagstick_shadow.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>

namespace {
// From the nearest point of the pole standing up from the origin to the point `from` (relative to the
// pole's foot) plus `t` along `sun`.
glm::vec3 pole_connection(const glm::vec3& from, const glm::vec3& sun, const float height, const float t) {
    const glm::vec3 at = from + sun * t;
    return glm::vec3(at.x, at.y - std::clamp(at.y, 0.0f, height), at.z);
}

// The shortest such connection for the ray from `from` towards `sun` (t >= 0): the distance is convex in
// t, so it is least at the best level with the pole's side (clamped to where the ray is beside it) or at
// the best against either end. Its direction is the way the distance grows as the point moves.
glm::vec3 pole_ray_connection(const glm::vec3& from, const glm::vec3& sun, const float height) {
    const float along = from.x * sun.x + from.z * sun.z;
    const float level_squared = std::max(sun.x * sun.x + sun.z * sun.z, 1.0e-6f);
    const float rise = std::max(sun.y, 1.0e-4f);
    const float low = std::max(-from.y / rise, 0.0f);
    const float high = std::max((height - from.y) / rise, 0.0f);
    glm::vec3 best = pole_connection(from, sun, height, std::clamp(-along / level_squared, low, high));
    for (const float t : {std::max(-(along + from.y * sun.y), 0.0f), std::max(-(along + (from.y - height) * sun.y), 0.0f)}) {
        const glm::vec3 other = pole_connection(from, sun, height, t);
        if (glm::dot(other, other) < glm::dot(best, best)) {
            best = other;
        }
    }
    return best;
}
}

flagstick_shadow_block make_flagstick_shadow_block(const std::vector<shadow_flagstick>& poles, const float radius) {
    flagstick_shadow_block block;
    const std::size_t count = std::min(poles.size(), static_cast<std::size_t>(max_shadow_flagsticks));
    block.header = glm::vec4(static_cast<float>(count), radius, 0.0f, 0.0f);
    for (std::size_t i = 0; i < count; ++i) {
        block.pole[i] = glm::vec4(poles[i].foot, poles[i].height);
    }
    return block;
}

glm::vec3 flagstick_shadow_across(const glm::vec3& towards_sun) {
    const float level = std::sqrt(towards_sun.x * towards_sun.x + towards_sun.z * towards_sun.z);
    return level > 1.0e-4f ? glm::vec3(towards_sun.z, 0.0f, -towards_sun.x) / level : glm::vec3(1.0f, 0.0f, 0.0f);
}

float flagstick_shadow_cover(const flagstick_shadow_block& block, const glm::vec3& pixel_dx, const glm::vec3& pixel_dy,
                             const glm::vec3& towards_sun, const glm::vec3& point) {
    const glm::vec3 sun = towards_sun;
    const int count = std::min(static_cast<int>(block.header.x), max_shadow_flagsticks);
    if (count == 0 || sun.y <= 0.0f) {
        return 0.0f;
    }
    const float radius = block.header.y;
    const glm::vec3 across = flagstick_shadow_across(sun);
    const float level = std::sqrt(sun.x * sun.x + sun.z * sun.z);
    // The most a pixel is across in any way, to rule out the poles too far to reach.
    const float widest = glm::length(pixel_dx) + glm::length(pixel_dy);
    const float farthest = std::max(radius, 0.5f * widest) + 0.5f * widest;
    float cover = 0.0f;
    for (int i = 0; i < count; ++i) {
        const glm::vec4 pole = block.pole[static_cast<std::size_t>(i)];
        const glm::vec3 from = point - glm::vec3(pole);
        const float flat_squared = from.x * from.x + from.z * from.z;
        // Out of reach: above the pole's top, or further across than the ray can come back.
        const float reach = std::max(pole.w + farthest - from.y, 0.0f) * level / sun.y + farthest;
        if (from.y > pole.w + farthest || flat_squared > reach * reach) {
            continue;
        }
        // The pole's own surface is never in its shadow.
        if (flat_squared <= radius * radius && from.y >= 0.0f && from.y <= pole.w) {
            continue;
        }
        const glm::vec3 connection = pole_ray_connection(from, sun, pole.w);
        const float gap = glm::length(connection);
        // One pixel across the way the shadow's edge faces here; the shadow is as wide as half of it at least,
        // soft over all of it, so its pixels sum to its width wherever it falls.
        const glm::vec3 facing = gap > 1.0e-5f ? connection / gap : across;
        const float pixel = std::abs(glm::dot(pixel_dx, facing)) + std::abs(glm::dot(pixel_dy, facing));
        const float half_width = std::max(radius, 0.5f * pixel);
        const float edge = std::clamp((gap - (half_width - 0.5f * pixel)) / std::max(pixel, 1.0e-5f), 0.0f, 1.0f);
        cover = std::max(cover, 1.0f - edge * edge * (3.0f - 2.0f * edge));
    }
    return cover;
}
