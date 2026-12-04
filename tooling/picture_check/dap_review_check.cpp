#include "dap_review_check.h"

#include "game/sky_clock.h"
#include "picture_rig.h"
#include "physics/vector_math.h"
#include "renderer/dap_pose.h"

#include <array>
#include <cstdio>
#include <string>

namespace {
constexpr int review_lines = 480;
constexpr int review_window_height = 1080;
constexpr float fov_degrees = 60.0f;
// Milliseconds into the dap: at rest, on the way in, around the contact, held and released.
constexpr std::array<int, 8> moments{0, 200, 350, 500, 588, 686, 1050, 1250};

rig_camera looking(const glm::vec3& eye, const glm::vec3& target) {
    rig_camera camera;
    camera.eye = eye;
    camera.target = target;
    camera.fov_degrees = fov_degrees;
    camera.clock_seconds = 3.0f;
    return camera;
}

render_remote_avatar golfer(const std::uint64_t id) {
    render_remote_avatar figure;
    figure.player_id = id;
    return figure;
}
}

bool run_dap_review(const check_course& course, const game_content& content, const lighting_palette& palette,
                    const std::string& asset_root, SDL_Window* window, const dap_review_options& options) {
    std::error_code made;
    std::filesystem::create_directories(options.out, made);
    picture_rig rig;
    if (!rig.init(window, course, content, palette, asset_root, review_window_height, review_lines)) { return false; }
    const game_state& game = course.game;
    const game_tuning& tuning = game.tuning;
    const float units = 1.0f / tuning.scale.meters_per_world_unit;
    const glm::vec3 forward = yaw_direction(game.player.yaw);
    const glm::vec3 first = anchor_on_terrain(game.area, game.player.position + forward * 4.0f);
    const glm::vec3 second = anchor_on_terrain(game.area, first + forward * (1.2f * units));
    const room_dap pair{1, 1, 2, 0, first, second};
    const glm::vec3 middle = (first + second) * 0.5f;
    const float eye_height = tuning.camera.walking_eye_height;
    const glm::vec3 side = yaw_left(forward);
    bool ok = true;
    std::printf("  dap review %s\n", options.label.c_str());
    rig.set_conditions(13.0f, false, shown_target(game.weather));
    for (const int ms : moments) {
        const std::int64_t now = static_cast<std::int64_t>(ms) * 1000;
        const dap_hand_pose mine = paired_dap_pose(pair, 1, now, tuning);
        const dap_hand_pose theirs = paired_dap_pose(pair, 2, now, tuning);
        render_remote_avatar asker = golfer(1);
        render_remote_avatar partner = golfer(2);
        pose_for_dap(asker, mine, first);
        pose_for_dap(partner, theirs, second);
        const glm::vec3 hands = middle + world_up * (tuning.dap.hand_height_meters * units);
        rig_camera from_asker = looking(first + world_up * eye_height, hands);
        from_asker.dap_hand = mine;
        from_asker.figures.push_back(partner);
        rig_camera from_partner = looking(second + world_up * eye_height, hands);
        from_partner.dap_hand = theirs;
        from_partner.figures.push_back(asker);
        rig_camera observer = looking(middle + side * (2.8f * units) + world_up * eye_height, hands - world_up * (0.3f * units));
        observer.figures = {asker, partner};
        for (const auto& [name, camera] : {std::pair<const char*, const rig_camera&>{"first", from_asker},
                                           {"partner", from_partner}, {"observer", observer}}) {
            rig_capture capture;
            for (int frame = 0; frame < 3; ++frame) { capture = rig.capture(camera); }
            if (capture.scene.empty()) {
                ok = false;
                continue;
            }
            const std::string file = options.label + "_" + name + "_" + std::to_string(ms) + ".bmp";
            ok = write_scene_bmp(options.out / file, capture.scene, capture.scene_width, capture.scene_height) && ok;
        }
    }
    rig.shutdown();
    return ok;
}
