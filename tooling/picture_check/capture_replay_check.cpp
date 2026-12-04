#include "capture_replay_check.h"

#include "picture_rig.h"

#include <cstdio>

namespace {
// The frames a new view needs to fetch its grass tiles.
constexpr int settle_frames = 4;

hot_pixels drawn(picture_rig& rig, const rig_camera& camera, const std::filesystem::path& bmp) {
    rig_capture picture;
    for (int frame = 0; frame < settle_frames; ++frame) { picture = rig.capture(camera); }
    write_scene_bmp(bmp, picture.scene, picture.scene_width, picture.scene_height);
    return find_hot_pixels(picture.scene, picture.scene_width, rig.picture().camcorder, rig.lighting().exposure, 8);
}

void print(const char* what, const hot_pixels& found) {
    std::printf("    %-16s %d non-finite, %d past the smear threshold", what, found.non_finite, found.over_smear);
    for (const hot_pixel& pixel : found.worst) {
        std::printf(" (%d, %d: %g %g %g)", pixel.x, pixel.y, static_cast<double>(pixel.color.r), static_cast<double>(pixel.color.g),
                    static_cast<double>(pixel.color.b));
    }
    std::printf("\n");
}
}

capture_replay_result replay_capture(const check_course& course, const game_content& content, const lighting_palette& palette,
                                     const std::string& asset_root, SDL_Window* window, const scene_capture& capture,
                                     const std::string& name, const std::filesystem::path& out) {
    capture_replay_result result;
    std::error_code made;
    std::filesystem::create_directories(out, made);
    picture_rig rig;
    if (!rig.init(window, course, content, palette, asset_root, capture.window_height, capture.scene_lines, std::nullopt,
                  capture.window_width)) {
        std::printf("  capture %s: cannot draw at %d x %d\n", name.c_str(), capture.window_width, capture.window_height);
        return result;
    }
    sky_controls sky;
    sky.pinned_hour = capture.hour;
    sky.pinned_date = capture.date;
    rig.set_sky(sky, capture.weather);
    rig_camera camera;
    camera.eye = capture.eye;
    camera.target = capture.target;
    camera.fov_degrees = capture.fov_degrees;
    camera.clock_seconds = capture.clock_seconds;
    camera.wind = glm::vec2(capture.wind.x, capture.wind.z);
    camera.magnification = capture.magnification;
    camera.ponds = true;
    camera.trees = true;
    camera.world = true;
    const hot_pixels found = drawn(rig, camera, out / (name + "_scene.bmp"));
    std::printf("  capture %s\n", name.c_str());
    print("whole", found);
    if (found.non_finite + found.over_smear > 0) {
        // Which part drew them: each left out in turn.
        for (const auto& [part, leave_out] : {std::pair<const char*, bool rig_camera::*>{"trees", &rig_camera::trees},
                                              {"ponds", &rig_camera::ponds}, {"world", &rig_camera::world}}) {
            rig_camera without = camera;
            without.*leave_out = false;
            print((std::string("without ") + part).c_str(), drawn(rig, without, out / (name + "_without_" + part + ".bmp")));
        }
    }
    rig.shutdown();
    result.ran = true;
    result.non_finite = found.non_finite;
    result.over_smear = found.over_smear;
    return result;
}
