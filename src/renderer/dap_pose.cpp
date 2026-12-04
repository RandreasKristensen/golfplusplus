#include "renderer/dap_pose.h"
#include "game/dap_rules.h"
#include "renderer/camera_local.h"
#include "renderer/figure_shape.h"
#include "renderer/prop_pieces.h"
#include "physics/vector_math.h"
#include <algorithm>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>
namespace {
float smooth(const float t) {
    const float c = clamp01(t);
    return c * c * (3.0f - 2.0f * c);
}
// A block from `start` along `along` for `length`, `width` across and
// `thickness` through, its through axis squared from `facing`.
dap_hand_block block_from(const glm::vec3& start, const glm::vec3& along, const glm::vec3& facing, const float length,
    const float width, const float thickness) {
    const glm::vec3 through = safe_normalize(facing - along * glm::dot(facing, along), facing);
    return {start + along * (0.5f * length), glm::cross(along, through), along, through,
        glm::vec3(0.5f * width, 0.5f * length, 0.5f * thickness)};
}
}
dap_hand_pose paired_dap_pose(const room_dap& pair, const std::uint64_t account, const std::int64_t now, const game_tuning& tuning) {
    const auto& t = tuning.dap;
    const float units = 1.0f / tuning.scale.meters_per_world_unit;
    const float h = tuning.camera.walking_eye_height * figure_height_scale;
    const bool first = account == pair.first;
    const glm::vec3 feet = first ? pair.first_position : pair.second_position;
    const glm::vec3 other = first ? pair.second_position : pair.first_position;
    const glm::vec3 front = safe_normalize(glm::vec3(other.x - feet.x, 0.0f, other.z - feet.z), yaw_direction(0.0f));
    const glm::vec3 left = yaw_left(front);
    const glm::vec3 right = -left;
    const dap_hand_size size{glm::vec3(t.palm_width_meters, t.palm_length_meters, t.palm_thickness_meters) * units,
        glm::vec2(t.finger_width_meters, t.finger_thickness_meters) * units,
        glm::vec3(t.finger_base_meters, t.finger_middle_meters, t.finger_tip_meters) * units, t.thumb_thickness_meters * units,
        glm::vec3(t.thumb_base_meters, t.thumb_middle_meters, t.thumb_tip_meters) * units, glm::radians(t.grip_curl_degrees)};
    // The figure's right arm.
    const glm::vec3 shoulder = feet + world_up * (figure_shoulder.y * h) + right * (figure_shoulder.x * h);
    const glm::vec3 rest = feet + world_up * (figure_hanging_hand.y * h) + right * (figure_hanging_hand.x * h);
    const glm::vec3 cocked = shoulder + (right * t.windup_out_meters - front * t.windup_back_meters - world_up * t.windup_drop_meters) * units;
    // The palm faces the body's middle; at contact the two palms touch at the
    // shared point, the hands side by side over each other's length.
    const glm::vec3 contact_palm = dap_contact_point(pair, tuning) - left * (0.5f * size.palm.z);
    const glm::vec3 contact_wrist = contact_palm - front * (0.5f * size.palm.y);
    const float phase = clamp01(server_seconds_between(pair.started_at, now) / t.seconds);
    // `raise` turns the hand from hanging (fingers down, thumb forward) to
    // raised (fingers at the partner, thumb up) and bends the elbow.
    glm::vec3 wrist;
    float raise = 1.0f;
    float grip = 0.0f;
    if (phase < t.windup_share) {
        raise = smooth(phase / t.windup_share);
        wrist = glm::mix(rest, cocked, raise);
    } else if (phase < t.contact_share) {
        // Accelerating all the way in: fastest as the palms meet.
        const float swing = (phase - t.windup_share) / (t.contact_share - t.windup_share);
        wrist = glm::mix(cocked, contact_wrist, swing * swing);
    } else if (phase < t.release_share) {
        wrist = contact_wrist;
        grip = smooth((phase - t.contact_share) / (t.clasp_share - t.contact_share));
    } else {
        // Let go at once, then the arm falls.
        const float fall = (phase - t.release_share) / (1.0f - t.release_share);
        grip = 1.0f - smooth(fall * 3.0f);
        raise = 1.0f - smooth(fall);
        wrist = glm::mix(contact_wrist, rest, smooth(fall));
    }
    const float angle = 0.5f * glm::pi<float>() * raise;
    const glm::vec3 fingers = -world_up * std::cos(angle) + front * std::sin(angle);
    const glm::vec3 thumb_side = glm::cross(fingers, left);
    // The elbow out of the shoulder-to-wrist line, down and out, as the arm is raised.
    const glm::vec3 reach = wrist - shoulder;
    const glm::vec3 out = world_up * -0.8f + right * 0.6f;
    const glm::vec3 bend = safe_normalize(out - reach * (glm::dot(out, reach) / std::max(glm::dot(reach, reach), 1e-6f)), right);
    const glm::vec3 elbow = 0.5f * (shoulder + wrist) + bend * (t.elbow_bend_share * glm::length(reach) * raise);
    return {shoulder, elbow, wrist, wrist + fingers * (0.5f * size.palm.y), fingers, left, thumb_side, grip,
        yaw_towards(feet, other), figure_arm_radius * h, size};
}
std::array<dap_hand_block, 7> dap_hand_blocks(const dap_hand_pose& pose) {
    const dap_hand_size& s = pose.size;
    const glm::vec3 f = pose.fingers;
    const glm::vec3 n = pose.facing;
    const glm::vec3 up = pose.thumb_side;
    std::array<dap_hand_block, 7> blocks;
    blocks[0] = block_from(pose.wrist, f, n, s.palm.y, s.palm.x, s.palm.z);
    // The finger band: each joint bends the same towards the palm; each
    // block reaches back half its thickness so a bent joint shows no gap.
    glm::vec3 joint = pose.wrist + f * s.palm.y - up * (0.5f * (s.palm.x - s.finger.x));
    for (int i = 0; i < 3; ++i) {
        const float bend = s.curl_radians * pose.grip * static_cast<float>(i + 1);
        const glm::vec3 along = f * std::cos(bend) + n * std::sin(bend);
        const glm::vec3 facing = n * std::cos(bend) - f * std::sin(bend);
        const float overlap = 0.5f * s.finger.y;
        blocks[1 + i] = block_from(joint - along * overlap, along, facing, s.finger_segments[i] + overlap, s.finger.x, s.finger.y);
        joint += along * s.finger_segments[i];
    }
    // The thumb from the heel of the palm on its thumb edge, out at 45 degrees;
    // gripped, its middle and tip fold forward over the back of the other's hand.
    const glm::vec3 open = glm::normalize(f + up);
    const std::array<glm::vec3, 3> gripped{open, glm::normalize(f * 0.8f + n * 0.6f), glm::normalize(f * 0.5f + n * 0.85f)};
    joint = pose.wrist + f * (0.2f * s.palm.y) + up * (0.5f * s.palm.x - 0.5f * s.thumb_thickness) + n * (0.25f * s.palm.z);
    for (int i = 0; i < 3; ++i) {
        const glm::vec3 along = safe_normalize(glm::mix(open, gripped[i], pose.grip), open);
        const float overlap = 0.5f * s.thumb_thickness;
        blocks[4 + i] = block_from(joint - along * overlap, along, n, s.thumb_segments[i] + overlap, s.thumb_thickness, s.thumb_thickness);
        joint += along * s.thumb_segments[i];
    }
    return blocks;
}
void append_dap_hand(prop_batch& batch, const dap_hand_pose& pose, const glm::vec3& skin, const glm::vec3& shirt, const bool arm) {
    if (arm) {
        for (const auto& [from, to] : {std::pair{pose.shoulder, pose.elbow}, std::pair{pose.elbow, pose.wrist}}) {
            batch.append(prop_mesh::cylinder, local_segment_model(glm::vec3(0.0f), glm::vec3(0, 0, 1), from, to, pose.arm_radius), shirt, 0.0f);
        }
        batch.append(prop_mesh::sphere, local_sphere_model(glm::vec3(0.0f), glm::vec3(0, 0, 1), pose.elbow, pose.arm_radius), shirt, 0.0f);
    }
    for (const dap_hand_block& block : dap_hand_blocks(pose)) {
        glm::mat4 frame(1.0f);
        frame[0] = glm::vec4(block.across, 0.0f);
        frame[1] = glm::vec4(block.along, 0.0f);
        frame[2] = glm::vec4(block.through, 0.0f);
        frame[3] = glm::vec4(block.centre, 1.0f);
        for (const glm::mat4& face : box_face_models(frame, block.half)) {
            batch.append(prop_mesh::quad, face, skin, 0.0f);
        }
    }
}
