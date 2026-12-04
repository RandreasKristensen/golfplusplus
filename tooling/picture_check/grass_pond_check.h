#pragma once

// Grass roots seen from the banks across a course's ponds, in the root-position
// shader variant: every visible root must lie outside every pond's exact outline
// (water_level_at) and further from it than a blade leans, as the world field
// promises. A root in water, or a blade that could lean over it, fails.
#include "grass_check.h"
grass_check_result check_grass_pond_views(const check_course& course, const lighting_palette& palette, const std::string& root,
                                          const std::filesystem::path& out);
