#pragma once
// One procedural dap for local first-person, remote figures and shadows,
// always the right hand: raised thumb up with the fingers pointing at the
// partner, swung in faster and faster until the palms slap at the paired
// midpoint, the fingers and thumb curled round the other's hand, held, then
// let go and fallen. The arm is the figure's own (figure_shape.h), bent at
// the elbow; the camera stays free. The hand is seven blocks: the palm,
// the four fingers as one band per joint, and the thumb's three.
#include "game/net_types.h"
#include "game/game_tuning.h"
#include "renderer/prop_batch.h"
#include <array>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
// The hand's sizes, in world units.
struct dap_hand_size {
    glm::vec3 palm{0.0f};              // width, length and thickness
    glm::vec2 finger{0.0f};            // the band's width and thickness
    glm::vec3 finger_segments{0.0f};   // base, middle and tip lengths
    float thumb_thickness = 0.0f;
    glm::vec3 thumb_segments{0.0f};    // base, middle and tip lengths
    float curl_radians = 0.0f;         // each finger joint's bend at a full grip
};
struct dap_hand_pose {
    glm::vec3 shoulder{0.0f};
    glm::vec3 elbow{0.0f};
    glm::vec3 wrist{0.0f};       // where the arm ends and the palm starts
    glm::vec3 palm{0.0f};        // the palm's centre
    glm::vec3 fingers{0.0f};     // the way the open fingers point
    glm::vec3 facing{0.0f};      // the way the palm faces
    glm::vec3 thumb_side{0.0f};  // across the palm, towards the thumb
    float grip = 0.0f;           // 0 open, 1 curled round the other's hand
    float yaw = 0.0f;            // the figure's, towards its partner
    float arm_radius = 0.0f;
    dap_hand_size size;
};
dap_hand_pose paired_dap_pose(const room_dap& pair, std::uint64_t account, std::int64_t now, const game_tuning& tuning);
// One block of the hand: its centre, its axes (across, along, through) and
// half its size along each.
struct dap_hand_block {
    glm::vec3 centre{0.0f};
    glm::vec3 across{0.0f};
    glm::vec3 along{0.0f};
    glm::vec3 through{0.0f};
    glm::vec3 half{0.0f};
};
// Palm, finger base, middle and tip, thumb base, middle and tip.
std::array<dap_hand_block, 7> dap_hand_blocks(const dap_hand_pose& pose);
// The hand; with `arm`, the bent arm to it too (first person: a figure draws its own).
void append_dap_hand(prop_batch& batch, const dap_hand_pose& pose, const glm::vec3& skin, const glm::vec3& shirt, bool arm);
