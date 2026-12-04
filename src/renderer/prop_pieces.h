#pragma once

// A prop's parts (game/prop_loader.h) as unit meshes placed in the world:
// what the world marker batch and the emote props draw. A box is its six
// faces. GL-free.

#include "game/prop_loader.h"
#include "renderer/mesh_instance.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

struct prop_piece {
    prop_mesh mesh = prop_mesh::sphere;
    glm::mat4 model{1.0f};
    glm::vec3 color{0.0f};
    const prop_part* part = nullptr;  // its glow and tag
};

// An animated part's frame within its model, selected by its data tag.
struct prop_part_pose {
    const char* tag = "";
    glm::mat4 frame{1.0f};
};

// A box's six faces, each a unit quad placed by `box` (its centre and turn)
// at `half` its size from the middle.
std::array<glm::mat4, 6> box_face_models(const glm::mat4& box, const glm::vec3& half);
// Every part of `model` in `frame` (the prop's own frame in the world).
std::vector<prop_piece> prop_pieces(const prop_model& model, const glm::mat4& frame,
                                     const std::optional<prop_part_pose>& pose = std::nullopt);
// How many pieces prop_pieces gives for `model`.
std::size_t prop_piece_count(const prop_model& model, prop_mesh mesh);
