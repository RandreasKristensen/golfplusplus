#include "renderer/cart_batch.h"

#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

#include "physics/vector_math.h"
#include "renderer/camera_local.h"
#include "renderer/prop_pieces.h"

namespace {
constexpr float no_glow = 0.0f;

constexpr std::size_t wheel_rim_segments = 12;
constexpr std::size_t wheel_spoke_count = 3;
// Besides its model's parts: the wheels, steering column, the steering
// wheel's rim and spokes; hub caps and the steering wheel's hub.
constexpr std::size_t cylinder_count = 4 + 1 + wheel_rim_segments + wheel_spoke_count;
constexpr std::size_t sphere_count = 4 + 1;

// The wheels' hubs in the cart's frame, from its model: right rear, left
// rear, right front, left front. A tyre's radius is its hub's height.
constexpr const char* wheel_points[] = {"wheel_right_rear", "wheel_left_rear", "wheel_right_front", "wheel_left_front"};
constexpr float tyre_width = 0.16f;
// The cart rests on the ground smoothed round each wheel, out to
// `ground_smoothing_radius` in `ground_smoothing_samples` directions, so it
// rides over small bumps and creases; its tyres float `tyre_clearance` over
// that, and never nearer the true ground than `tyre_least_clearance`, checked
// round each tyre's lower half at both its edges.
constexpr float ground_smoothing_radius = 0.7f;
constexpr std::size_t ground_smoothing_samples = 8;
constexpr float tyre_clearance = 0.04f;
constexpr float tyre_least_clearance = 0.01f;
constexpr std::array<float, 3> tyre_check_degrees{-45.0f, 0.0f, 45.0f};

// The steering wheel before the driver's seat, round its model's point: how
// far its face leans back from upright, and how far it turns at full steer.
constexpr float wheel_lean_degrees = 40.0f;
// A radio dot's share of the dots' pitch, and how far in front of the display it sits.
constexpr float radio_dot_share = 0.8f;
constexpr float radio_dot_lift = 0.0008f;
constexpr float wheel_radius = 0.19f;
constexpr float wheel_rim_radius = 0.017f;
constexpr float wheel_spoke_radius = 0.012f;
constexpr float wheel_hub_radius = 0.035f;
constexpr float wheel_column_length = 0.42f;
constexpr float wheel_column_radius = 0.024f;
constexpr float wheel_full_turn_degrees = 110.0f;
}

std::size_t cart_vertex_count(const prop_model& model) {
    return prop_model_vertex_count(model) + cylinder_count * prop_mesh_vertex_count(prop_mesh::cylinder) +
           sphere_count * prop_mesh_vertex_count(prop_mesh::sphere);
}

glm::mat4 cart_frame(const render_cart& cart) {
    const glm::vec3 up = safe_normalize(cart.up, world_up);
    const glm::vec3 heading = cart.forward.value_or(yaw_direction(cart.yaw));
    const glm::vec3 forward = safe_normalize(heading - up * glm::dot(heading, up), heading);
    glm::mat4 frame(1.0f);
    frame[0] = glm::vec4(glm::normalize(glm::cross(up, forward)), 0.0f);
    frame[1] = glm::vec4(up, 0.0f);
    frame[2] = glm::vec4(forward, 0.0f);
    frame[3] = glm::vec4(cart.position, 1.0f);
    return frame;
}

render_cart cart_on_ground(const glm::vec3& position, const float yaw, const prop_model& model,
                           const std::function<float(const glm::vec3&)>& ground_height) {
    render_cart cart;
    cart.position = glm::vec3(position.x, 0.0f, position.z);
    cart.yaw = yaw;
    // [side][end]: right then left, rear then front; their feet on the ground.
    std::array<std::array<glm::vec3, 2>, 2> wheels{};
    for (std::size_t i = 0; i < 4; ++i) {
        wheels[i % 2][i / 2] = model.point(wheel_points[i]);
    }

    // Tilted along the smoothed rise from its rear wheels to its front ones
    // and from its right wheels to its left ones.
    const glm::mat4 level = cart_frame(cart);
    const auto smoothed_ground = [&](const glm::vec3& wheel) {
        float sum = ground_height(wheel);
        for (std::size_t i = 0; i < ground_smoothing_samples; ++i) {
            const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(ground_smoothing_samples);
            sum += ground_height(wheel + glm::vec3(std::cos(angle), 0.0f, std::sin(angle)) * ground_smoothing_radius);
        }
        return sum / static_cast<float>(ground_smoothing_samples + 1);
    };
    const auto foot = [&wheels](const std::size_t side, const std::size_t end) {
        return glm::vec3(wheels[side][end].x, 0.0f, wheels[side][end].z);
    };
    std::array<std::array<float, 2>, 2> ground{};
    for (std::size_t side = 0; side < 2; ++side) {
        for (std::size_t end = 0; end < 2; ++end) {
            ground[side][end] = smoothed_ground(glm::vec3(level * glm::vec4(foot(side, end), 1.0f)));
        }
    }
    const float rise_ahead = 0.5f * (ground[0][1] + ground[1][1] - ground[0][0] - ground[1][0]);
    const float rise_left = 0.5f * (ground[1][0] + ground[1][1] - ground[0][0] - ground[0][1]);
    const glm::vec3 along = glm::vec3(level[2]) * (foot(0, 1).z - foot(0, 0).z) + world_up * rise_ahead;
    const glm::vec3 across = glm::vec3(level[0]) * (foot(1, 0).x - foot(0, 0).x) + world_up * rise_left;
    cart.up = safe_normalize(glm::cross(along, across), world_up);

    // Its tyres at the clearance over the smoothed ground on average, lifted
    // further where the true ground would come nearer than the least.
    const glm::mat4 tilted = cart_frame(cart);
    float lift = 0.0f;
    for (std::size_t side = 0; side < 2; ++side) {
        for (std::size_t end = 0; end < 2; ++end) {
            const glm::vec3 bottom(tilted * glm::vec4(foot(side, end), 1.0f));
            lift += 0.25f * (ground[side][end] + tyre_clearance - bottom.y);
        }
    }
    for (const auto& side : wheels) {
        for (const glm::vec3& hub : side) {
            const float tyre_radius = hub.y;
            for (const float edge : {-0.5f * tyre_width, 0.5f * tyre_width}) {
                for (const float degrees : tyre_check_degrees) {
                    const float angle = glm::radians(degrees);
                    const glm::vec3 local(hub.x + edge, tyre_radius * (1.0f - std::cos(angle)), hub.z + tyre_radius * std::sin(angle));
                    const glm::vec3 point(tilted * glm::vec4(local, 1.0f));
                    lift = std::max(lift, ground_height(point) + tyre_least_clearance - point.y);
                }
            }
        }
    }
    cart.position.y = lift;
    return cart;
}

render_cart cart_rolled(const glm::vec3& position, const float yaw, const bool on_left_side, const float angle,
                        const prop_model& model, const std::function<float(const glm::vec3&)>& ground_height) {
    const render_cart standing = cart_on_ground(position, yaw, model, ground_height);
    const glm::mat4 frame = cart_frame(standing);
    // About the line under its outer tyres on that side, along its length:
    // turning its roof towards that side (its +x is its left).
    const float half_track = std::abs(model.point(wheel_points[1]).x) + 0.5f * tyre_width;
    const float side = on_left_side ? 1.0f : -1.0f;
    const glm::vec3 pivot(side * half_track, 0.0f, 0.0f);
    const glm::mat4 turn = glm::translate(glm::mat4(1.0f), pivot) *
        glm::rotate(glm::mat4(1.0f), -side * angle, glm::vec3(0.0f, 0.0f, 1.0f)) * glm::translate(glm::mat4(1.0f), -pivot);
    const glm::mat4 rolled = frame * turn;

    render_cart cart;
    cart.yaw = yaw;
    cart.up = glm::vec3(rolled[1]);
    cart.forward = glm::vec3(rolled[2]);
    cart.position = glm::vec3(rolled[3]);
    // Its lowest point, of everything drawn of it, onto the ground.
    prop_batch drawn;
    append_cart_model(drawn, cart, model, scene_colors{});
    float lift = -std::numeric_limits<float>::max();
    for (const prop_vertex& vertex : drawn.opaque_vertices()) {
        lift = std::max(lift, ground_height(vertex.position) + tyre_least_clearance - vertex.position.y);
    }
    cart.position += world_up * lift;
    return cart;
}

glm::vec3 bag_paint_color(const figure_colors& colors, const gear_paint& paint) {
    return colors.bag_paints.empty() ? glm::vec3(1.0f) : colors.bag_paints[gear_paint_index(paint, colors.bag_paints.size())];
}

glm::vec3 cart_paint_color(const figure_colors& colors, const gear_paint& paint) {
    return colors.cart_paints.empty() ? glm::vec3(1.0f) : colors.cart_paints[gear_paint_index(paint, colors.cart_paints.size())];
}

void append_cart_model(prop_batch& batch, const render_cart& cart, const prop_model& model, const scene_colors& colors) {
    const glow_floors& glow = colors.glow;
    // Built in the cart's frame (x towards its left, y up, z forward, world
    // units), under the middle of its seat at the bottom of its wheels, then
    // set in the world by cart_frame: its model's parts, then the wheels and
    // the steering wheel, which turn.
    const glm::mat4 frame = cart_frame(cart);
    append_prop_model(batch, model, frame, glow, std::nullopt, cart_paint_color(colors.figures, cart.paint));
    const glm::vec3 feet(0.0f);
    const glm::vec3 facing(0.0f, 0.0f, 1.0f);
    const glm::vec3 rubber = model.color("rubber");
    const glm::vec3 trim = model.color("trim");
    const auto cylinder = [&](const glm::vec3& local, const glm::vec3& rotation, const glm::vec3& scale, const glm::vec3& color) {
        batch.append(prop_mesh::cylinder, frame * local_cylinder_model(feet, facing, local, rotation, scale), color, no_glow);
    };
    const auto rod = [&](const glm::vec3& from, const glm::vec3& to, const float radius, const glm::vec3& color) {
        batch.append(prop_mesh::cylinder, frame * local_segment_model(feet, facing, from, to, radius), color, no_glow);
    };

    for (const char* name : wheel_points) {
        const glm::vec3 hub = model.point(name);
        cylinder(hub, glm::vec3(0.0f, 0.0f, glm::radians(-90.0f)), glm::vec3(hub.y, tyre_width, hub.y), rubber);
        batch.append(prop_mesh::sphere, frame * local_sphere_model(feet, facing, glm::vec3(hub.x * 1.1f, hub.y, hub.z), 0.085f),
                     model.color("hub_cap"), no_glow);
    }

    // The steering wheel faces the driver's chest on a column down into the
    // dash; across its face run `side` (the cart's left) and `rise` (up it).
    const float lean = glm::radians(wheel_lean_degrees);
    const glm::vec3 hub = model.point("steering_wheel");
    const glm::vec3 towards_driver(0.0f, std::sin(lean), -std::cos(lean));
    const glm::vec3 side(1.0f, 0.0f, 0.0f);
    const glm::vec3 rise(0.0f, std::cos(lean), std::sin(lean));
    rod(hub - towards_driver * wheel_column_length, hub, wheel_column_radius, trim);
    const float turn = -glm::clamp(cart.steer, -1.0f, 1.0f) * glm::radians(wheel_full_turn_degrees);
    const auto rim_point = [&](const float angle) {
        return hub + (side * std::cos(angle + turn) + rise * std::sin(angle + turn)) * wheel_radius;
    };
    const float pi = glm::pi<float>();
    const float rim_step = 2.0f * pi / static_cast<float>(wheel_rim_segments);
    for (std::size_t i = 0; i < wheel_rim_segments; ++i) {
        rod(rim_point(rim_step * static_cast<float>(i)), rim_point(rim_step * static_cast<float>(i + 1)), wheel_rim_radius,
            rubber);
    }
    // Held straight, its spokes run out to either side and down.
    for (const float angle : std::array<float, wheel_spoke_count>{0.0f, pi, 1.5f * pi}) {
        rod(hub, rim_point(angle), wheel_spoke_radius, trim);
    }
    batch.append(prop_mesh::sphere, frame * local_sphere_model(feet, facing, hub, wheel_hub_radius), trim, no_glow);

    // The radio's lit dots, facing the seats just in front of its display.
    if (cart.radio && cart.radio->rows > 0) {
        const render_radio_face& face = *cart.radio;
        const glm::vec3 centre = model.point("radio_display_center");
        const float pitch = model.point("radio_display_size").y / static_cast<float>(face.rows + 2);
        const glm::vec3 towards_seats = glm::normalize(model.point("radio_display_normal"));
        const glm::vec3 facing_seats(0.0f, glm::pi<float>(), 0.0f);
        const glm::vec2 half(pitch * radio_dot_share * 0.5f);
        for (int row = 0; row < face.rows; ++row) {
            for (int column = 0; column < face.columns; ++column) {
                if (face.lit[static_cast<std::size_t>(row * face.columns + column)] == 0) {
                    continue;
                }
                const glm::vec3 at = centre + towards_seats * radio_dot_lift +
                    glm::vec3((static_cast<float>(face.columns - 1) * 0.5f - static_cast<float>(column)) * pitch,
                              (static_cast<float>(face.rows - 1) * 0.5f - static_cast<float>(row)) * pitch, 0.0f);
                batch.append(prop_mesh::quad, frame * local_panel_model(feet, facing, at, facing_seats, half), model.color("radio_lit"),
                             glow.display);
            }
        }
    }
}

int radio_face_columns(const prop_model& model, const int rows) {
    const glm::vec3 size = model.point("radio_display_size");
    return std::max(0, static_cast<int>(std::floor(size.x / (size.y / static_cast<float>(rows + 2)))) - 2);
}
