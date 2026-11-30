#pragma once

// Where a golf cart stands and where its seats are: plain geometry the game
// and the server share (game/golf_cart.h plays the cart; the server checks
// the reach to a seat and parks a room's carts with it). Pure.

#include "game/game_tuning.h"
#include "physics/cart_dynamics.h"
#include "physics/solid.h"

#include <cstddef>
#include <optional>

#include <glm/vec3.hpp>

// The driver's seat is on the cart's left, the passenger's on its right.
enum class cart_seat {
    driver,
    passenger
};

// The seat a coded number (a row, a reducer argument) names, or nullopt.
inline std::optional<cart_seat> cart_seat_from_index(const int index) {
    return index >= 0 && index <= static_cast<int>(cart_seat::passenger) ? std::optional<cart_seat>(static_cast<cart_seat>(index))
                                                                         : std::nullopt;
}

struct cart_pose {
    glm::vec3 position{0.0f};  // the ground under the middle of its seat
    float yaw = 0.0f;          // see yaw_direction in physics/vector_math.h
};

// The top speed a cart of `spec` drives at in the game: its real governed
// speed times cart.time_scale.
float game_top_speed(const cart_spec& spec, const cart_tuning& tuning);

// Where someone sat in `seat` has their feet.
glm::vec3 seat_position(const cart_pose& cart, cart_seat seat, const cart_tuning& tuning);
// Where someone stepping out of `seat` stands: beside it, outside the cart.
glm::vec3 step_out_position(const cart_pose& cart, cart_seat seat, const cart_tuning& tuning);
// The cart someone sat in `seat` at `feet`, facing `yaw`, sits in.
cart_pose cart_around_seat(const glm::vec3& feet, float yaw, cart_seat seat, const cart_tuning& tuning);
// Where a bag strapped behind `seat` stands, on the ground under it.
glm::vec3 bag_spot(const cart_pose& cart, cart_seat seat, const cart_tuning& tuning);
// A cart at `pose` as a solid: its body's rectangle (cart.body_*), `height`
// tall, stopping people and carts.
solid cart_solid(const cart_pose& pose, const cart_tuning& tuning, float height);
// Close enough (XZ) to `seat` to step into it.
bool in_seat_reach(const cart_pose& cart, cart_seat seat, const glm::vec3& position, const cart_tuning& tuning);
// Outwards from the cart on `seat`'s side.
glm::vec3 seat_side_direction(const cart_pose& cart, cart_seat seat);
// Standing at `seat`'s door (XZ): outside the cart's side there, within
// cart.door_depth of it and cart.door_half_length along it of the seat.
bool at_seat_door(const cart_pose& cart, cart_seat seat, const glm::vec3& position, const cart_tuning& tuning);
// The other seat of a cart.
cart_seat other_seat(cart_seat seat);

// Parking spot `slot` beside the hole whose start is `start`, facing down it
// towards `pin`: park_ahead_distance down the hole and park_side_distance to
// its right, each further slot park_spacing further out. Its height is the
// start's; place it on the ground with the area's heights.
cart_pose parked_cart_pose(const glm::vec3& start, const glm::vec3& pin, std::size_t slot, const cart_tuning& tuning);
