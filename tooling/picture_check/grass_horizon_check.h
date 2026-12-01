#pragma once

// The rough's blades against the sky. From a ball's eye a few centimetres up
// in the course's longest rough run, every blade within reach stands above
// the horizon, the far ones faint (renderer/grass_renderer.h). Each view is
// drawn through the game's whole renderer with the scene cleared to the sky's
// zenith and to magenta; the cleared colour must never show, so every pixel
// must be bit-identical. Failures write both pictures.

#include "check_support.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

struct grass_horizon_result {
    bool ran = false;
    int pictures = 0;
    int failures = 0;
    long long blade_pixels = 0;  // green pixels above the horizon, so the views hold blades against the sky
};

grass_horizon_result check_grass_horizon(const check_course& course, const game_content& content, const lighting_palette& palette,
                                         const std::string& asset_root, SDL_Window* window, const std::filesystem::path& out);
