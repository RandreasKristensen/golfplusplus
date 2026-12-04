#pragma once

// The sun's shadow of a flagstick's pole, which the shadow map cannot hold: a
// pole is far thinner than one of its texels, so a map only ever speckles it.
// Instead every receiver of the map's light (assets/picture/shaders/
// shadow_map_light.glsl, whose arithmetic this mirrors line for line, for
// tests) asks the poles directly: a point is in shadow where the ray from it
// to the sun passes close to the pole's segment, soft at the edge. The shadow
// is as wide as the pole is drawn (world_marker_batch.h's flagstick_draw_radius)
// at every distance: the pole's real radius, or half a pixel of the pass where
// that is wider, measured on the receiving surface itself, in the way the
// shadow's edge faces (shadow_map_light.glsl takes the pixel from the screen
// derivatives of the point's world position), so a shadow lying across a grazing
// view is still a pixel thick; no map reach or fade limits it. GL-free.

#include <array>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

inline constexpr const char* flagstick_shadow_block_name = "flagstick_shadows";
inline constexpr unsigned int flagstick_shadow_binding = 1;
// The most standing flagsticks an area casts the shadows of: shadow_map_light.glsl's
// `max_flagsticks`. A test holds every shipped area to it.
inline constexpr int max_shadow_flagsticks = 32;

// One standing pole: its foot and how tall it is.
struct shadow_flagstick {
    glm::vec3 foot{0.0f};
    float height = 0.0f;
    bool operator==(const shadow_flagstick& other) const { return foot == other.foot && height == other.height; }
};

// std140, field for field as shadow_map_light.glsl declares the block.
struct flagstick_shadow_block {
    glm::vec4 header{0.0f};  // x: how many poles stand; y: a pole's real radius
    std::array<glm::vec4, max_shadow_flagsticks> pole{};  // xyz: the foot; w: the height
};
static_assert(sizeof(flagstick_shadow_block) == (1 + max_shadow_flagsticks) * sizeof(glm::vec4),
              "flagstick_shadow_block must match std140");

// The block for `poles` of real `radius`; the first max_shadow_flagsticks if there are more.
flagstick_shadow_block make_flagstick_shadow_block(const std::vector<shadow_flagstick>& poles, float radius);

// The horizontal direction across a pole's shadow, unit length, for the sun `towards_sun` (unit length).
glm::vec3 flagstick_shadow_across(const glm::vec3& towards_sun);

// How much of the sun the poles of `block` take away from `point`, 0..1, the sun being `towards_sun` (unit
// length). `pixel_dx` and `pixel_dy` are how the point moves to the pixel beside it and the one above it
// on the surface it lies on: the shadow is a pixel soft, and at least a pixel thick, in whichever way
// its edge faces.
float flagstick_shadow_cover(const flagstick_shadow_block& block, const glm::vec3& pixel_dx, const glm::vec3& pixel_dy,
                             const glm::vec3& towards_sun, const glm::vec3& point);
