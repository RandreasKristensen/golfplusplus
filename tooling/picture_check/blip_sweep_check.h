#pragma once

// Hunts the white blip (docs/todo/white_blip.md) with no one playing: on each
// hole, eyes along the line of play and round the green look towards the flag,
// turned through many small steps, on an overcast day, a clear one and a
// floodlit night, through the game's whole renderer with trees, ponds and the
// placed world. Every view with a scene pixel that is not finite, or by day
// past the smear's threshold (at night the lit lamps are), is written as a
// capture (renderer/scene_capture.h) to `out`, `<course>_<n>.json`, for
// --capture=<file> to draw again and say which part drew it.

#include "check_support.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <optional>

struct blip_sweep_result {
    bool ran = false;
    long long views = 0;
    int faulty = 0;  // views written as captures
};

// `only_hole`: sweep just that hole (1-based).
blip_sweep_result run_blip_sweep(const check_course& course, const course_definition& definition, const game_content& content,
                                 const lighting_palette& palette, const std::string& asset_root, SDL_Window* window,
                                 const std::filesystem::path& out, std::optional<int> only_hole);
