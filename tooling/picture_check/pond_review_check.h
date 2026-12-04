#pragma once

// Ponds as a golfer on the bank sees them, for a person to compare before and
// after a change to how water or its banks are drawn: the course's two largest
// ponds from four banks each, eyes 1.7 m up, looking across at the far bank
// with three golfers standing on it, through the game's whole renderer at 360
// lines on an overcast day with a light wind and on a calm clear one. The
// scene before picture processing goes to `out` as raw floats and a BMP, the
// TV picture as a BMP: `<label>_<view>_<case>_scene.f32|bmp`, `..._tv.bmp`.
// With `against` (another label's run) each scene is compared exactly and the
// differing pixels printed; the run fails when a picture is missing.

#include "check_support.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

struct pond_review_options {
    std::string label;
    std::string against;  // empty: just capture
    std::filesystem::path out;
};

bool run_pond_review(const check_course& course, const game_content& content, const lighting_palette& palette,
                     const std::string& asset_root, SDL_Window* window, const pond_review_options& options);
