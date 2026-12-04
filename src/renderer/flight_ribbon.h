#pragma once

// GL-free: a shot's flight line as camera-facing triangles a fixed number of
// target pixels wide at every distance, the way a line would be drawn if wide
// lines existed (core GL and SDL_GPU draw lines one pixel wide only). Each
// point is pushed sideways across the line as it appears on screen; a part of
// the line behind the camera is cut off at the near side.

#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

// Six world positions (two triangles) per drawn segment of `points`, for a
// target of `target_size` pixels seen through `view` and `proj`.
std::vector<glm::vec3> flight_ribbon(const std::vector<glm::vec3>& points, const glm::mat4& view,
                                     const glm::mat4& proj, glm::vec2 target_size, float width_pixels);
