#pragma once

// A dap for a person to compare before and after a change to how it is drawn.
// Two right-handed golfers greet on the course, captured through the game's
// whole renderer at noon from the asker's eyes, the partner's and an
// observer's beside them, at points through the server's timeline: the scene
// before picture processing as a BMP in `out`, named `<label>_<view>_<ms>.bmp`.

#include "check_support.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

struct dap_review_options {
    std::string label;
    std::filesystem::path out;
};

bool run_dap_review(const check_course& course, const game_content& content, const lighting_palette& palette,
                    const std::string& asset_root, SDL_Window* window, const dap_review_options& options);
