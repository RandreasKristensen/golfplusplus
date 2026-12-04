#pragma once

// The rangefinder held up (game/rangefinder.h), as through a golf laser
// rangefinder's eyepiece: the eyepiece's outline round the magnified view
// (renderer/eyepiece_pass.h), an LCD aiming circle with crosshairs at the centre and a lock ring round it on the flag,
// brackets on the flagstick, the flag lock above, the distance, the
// height and the plays-like distance below and the wind lower left like a
// status icon. GL-free.

#include "game/text_assets.h"
#include "renderer/overlay_batch.h"
#include "renderer/render_data.h"

#include <cstddef>
#include <optional>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

// The eyepiece's radius, a share of half the picture's height; its outline
// is drawn this many pixels wide outside it.
inline constexpr float eyepiece_radius_share = 0.90f;
inline constexpr int eyepiece_outline_pixels = 3;

// `proj` narrowed `magnification` times about the middle of the view.
glm::mat4 zoomed_projection(const glm::mat4& proj, float magnification);
// Where the eyepiece shows a world point, in overlay clip space: `view_proj`
// through the zoom. Nullopt behind the camera or outside the depth range.
std::optional<glm::vec2> project_through_eyepiece(const glm::mat4& view_proj, float magnification, const glm::vec3& world_position);
// Whether an overlay clip point lies in the eyepiece's round view, `inset_pixels` in from its rim.
bool in_eyepiece_view(const overlay_grid& grid, glm::vec2 point, float inset_pixels = 0.0f);
// Drops the quads the batch gained from vertex `first_vertex` on that are not wholly inside the eyepiece's view,
// leaving a gap of the eyepiece's outline width to its rim.
void clip_to_eyepiece_view(overlay_batch& batch, std::size_t first_vertex);

void draw_rangefinder(overlay_batch& batch, const text_assets& text, const render_data& data, const glm::mat4& view_proj);
