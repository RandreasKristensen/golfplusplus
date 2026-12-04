#include "renderer/flight_ribbon.h"

#include <cstddef>
#include <optional>

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

namespace {

// Nothing nearer the eye than this is drawn, so no point is pushed sideways
// by a depth of zero or less.
constexpr float nearest_depth = 0.05f;

struct ribbon_point {
    glm::vec3 world{0.0f};
    float depth = 0.0f;
    glm::vec2 pixel{0.0f};
};

ribbon_point project(const glm::vec3& world, const glm::mat4& view_proj, const glm::vec2 target_size) {
    const glm::vec4 clip = view_proj * glm::vec4(world, 1.0f);
    ribbon_point point{world, clip.w, glm::vec2(0.0f)};
    if (clip.w > 0.0f) {
        point.pixel = (glm::vec2(clip) / clip.w * 0.5f + 0.5f) * target_size;
    }
    return point;
}

// The unit screen direction square to the line from `from` to `to`.
std::optional<glm::vec2> across(const glm::vec2 from, const glm::vec2 to) {
    const glm::vec2 along = to - from;
    const float length = glm::length(along);
    if (length < 1.0e-4f) {
        return std::nullopt;
    }
    return glm::vec2(-along.y, along.x) / length;
}

}  // namespace

std::vector<glm::vec3> flight_ribbon(const std::vector<glm::vec3>& points, const glm::mat4& view,
                                     const glm::mat4& proj, const glm::vec2 target_size, const float width_pixels) {
    std::vector<glm::vec3> triangles;
    if (points.size() < 2 || target_size.x <= 0.0f || target_size.y <= 0.0f) {
        return triangles;
    }
    const glm::mat4 view_proj = proj * view;
    std::vector<ribbon_point> projected;
    projected.reserve(points.size());
    for (const glm::vec3& point : points) {
        projected.push_back(project(point, view_proj, target_size));
    }
    const auto in_front = [&](const std::size_t i) { return projected[i].depth >= nearest_depth; };

    // Each point's sideways direction, from its neighbours in front of the
    // eye, so neighbouring segments share their edge.
    std::vector<std::optional<glm::vec2>> sides(points.size());
    for (std::size_t i = 0; i < points.size(); ++i) {
        if (!in_front(i)) {
            continue;
        }
        const std::size_t before = i > 0 && in_front(i - 1) ? i - 1 : i;
        const std::size_t after = i + 1 < points.size() && in_front(i + 1) ? i + 1 : i;
        sides[i] = across(projected[before].pixel, projected[after].pixel);
    }

    const glm::vec3 right(view[0][0], view[1][0], view[2][0]);
    const glm::vec3 up(view[0][1], view[1][1], view[2][1]);
    const float half_width = 0.5f * width_pixels;
    // The world offset that moves a point at `depth` by `side` pixels.
    const auto offset = [&](const glm::vec2 side, const float depth) {
        return right * (side.x * half_width * 2.0f * depth / (proj[0][0] * target_size.x)) +
               up * (side.y * half_width * 2.0f * depth / (proj[1][1] * target_size.y));
    };

    triangles.reserve((points.size() - 1) * 6);
    for (std::size_t i = 0; i + 1 < points.size(); ++i) {
        ribbon_point a = projected[i];
        ribbon_point b = projected[i + 1];
        std::optional<glm::vec2> side_a = sides[i];
        std::optional<glm::vec2> side_b = sides[i + 1];
        if (!in_front(i) && !in_front(i + 1)) {
            continue;
        }
        if (!in_front(i) || !in_front(i + 1)) {
            ribbon_point& behind = in_front(i) ? b : a;
            const float share = (nearest_depth - a.depth) / (b.depth - a.depth);
            behind = project(a.world + (b.world - a.world) * share, view_proj, target_size);
            behind.depth = nearest_depth;
            (in_front(i) ? side_b : side_a) = std::nullopt;
        }
        const glm::vec2 own = across(a.pixel, b.pixel).value_or(glm::vec2(1.0f, 0.0f));
        const glm::vec3 a_side = offset(side_a.value_or(own), a.depth);
        const glm::vec3 b_side = offset(side_b.value_or(own), b.depth);
        triangles.insert(triangles.end(), {a.world - a_side, a.world + a_side, b.world + b_side,
                                           a.world - a_side, b.world + b_side, b.world - b_side});
    }
    return triangles;
}
