#include "renderer/shadow_map_fit.h"

#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat3x3.hpp>

namespace {
// The map's depth reaches this many extents either side of its middle along
// the sun: past every caster and the long strip of ground a low sun lights.
constexpr float depth_reach = 4.0f;
// Past this the sun counts as overhead and the light's "up" is north.
constexpr float overhead_sine = 0.999f;
}

glm::mat3 shadow_light_rotation(const glm::vec3& towards_sun) {
    const glm::vec3 z = safe_normalize(towards_sun, world_up);
    const glm::vec3 reference = std::abs(z.y) > overhead_sine ? glm::vec3(0.0f, 0.0f, -1.0f) : world_up;
    const glm::vec3 x = glm::normalize(glm::cross(reference, z));
    const glm::vec3 y = glm::cross(z, x);
    // Rows x, y, z: glm is column-major, so build the transpose.
    return glm::transpose(glm::mat3(x, y, z));
}

shadow_map_fit fit_shadow_map(const glm::vec3& towards_sun, const glm::vec3& eye,
                              const float extent, const int resolution) {
    const glm::mat3 rotation = shadow_light_rotation(towards_sun);
    const glm::vec3 middle = rotation * eye;
    const float texel = extent / static_cast<float>(std::max(1, resolution));
    const float half = extent * 0.5f;
    // The corner on the texel grid; the extent is a whole number of texels.
    const float left = std::floor((middle.x - half) / texel) * texel;
    const float bottom = std::floor((middle.y - half) / texel) * texel;
    const float reach = extent * depth_reach;
    // The view looks down -z, so depth runs from the sun's side.
    const glm::mat4 proj = glm::ortho(left, left + extent, bottom, bottom + extent, -(middle.z + reach), -(middle.z - reach));
    shadow_map_fit fit;
    fit.view_proj = proj * glm::mat4(rotation);
    // Light space is (left + extent * u, bottom + extent * v, middle.z + reach - 2 * reach * depth) for the map's
    // coordinates; worked in doubles so a far course's offset costs the world nothing.
    const glm::dmat3 to_world = glm::transpose(glm::dmat3(rotation));
    const double depth_span = -2.0 * static_cast<double>(reach);
    const glm::dvec3 map_x = to_world * glm::dvec3(extent, 0.0, 0.0);
    const glm::dvec3 map_y = to_world * glm::dvec3(0.0, extent, 0.0);
    const glm::dvec3 map_z = to_world * glm::dvec3(0.0, 0.0, depth_span);
    const glm::dvec3 map_origin = to_world * glm::dvec3(left, bottom, static_cast<double>(middle.z) + reach);
    fit.world_from_map = glm::mat4(glm::vec4(map_x, 0.0f), glm::vec4(map_y, 0.0f), glm::vec4(map_z, 0.0f), glm::vec4(map_origin, 1.0f));
    fit.depth_range = 2.0f * reach;
    fit.corner = glm::vec2(left, bottom);
    fit.depth_middle = middle.z;
    return fit;
}
