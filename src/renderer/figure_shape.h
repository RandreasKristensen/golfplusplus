#pragma once

// The other-player figure's proportions (remote_avatar_batch.h draws it),
// shared with the dap's hand so my arm in first person is the figure's arm.
// In the figure's frame (x left, y up, z forward), as fractions of its height:
// the left one, the right mirrored.

#include <glm/vec3.hpp>

inline constexpr float figure_height_scale = 1.08f;  // the figure's height over the walking eye height
const glm::vec3 figure_shoulder(0.168f, 0.78f, 0.0f);
const glm::vec3 figure_hanging_hand(0.212f, 0.46f, 0.0f);
inline constexpr float figure_arm_radius = 0.045f;
