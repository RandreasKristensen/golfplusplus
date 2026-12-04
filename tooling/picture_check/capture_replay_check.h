#pragma once

// A view captured in play (F9 in god mode, renderer/scene_capture.h) drawn again
// through the game's whole renderer: the same course, camera, clock, weather and
// picture size, trees, ponds and the placed world included. Its pixels that are
// not finite or past the smear's threshold are reported; when there are any,
// the view is drawn again without the trees, without the ponds and without the
// placed world, to say which of them drew them. The scene goes to `out` as
// `<name>_scene.bmp` (and `<name>_without_<part>.bmp`). Captures kept in
// tooling/picture_check/captures/ are replayed by --captures, so a fault seen
// once cannot come back unseen.

#include "check_support.h"
#include "renderer/scene_capture.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

struct capture_replay_result {
    bool ran = false;
    int non_finite = 0;
    int over_smear = 0;
};

capture_replay_result replay_capture(const check_course& course, const game_content& content, const lighting_palette& palette,
                                     const std::string& asset_root, SDL_Window* window, const scene_capture& capture,
                                     const std::string& name, const std::filesystem::path& out);
