#include "core/app.h"
#include <chrono>

#include "game/mode_dispatch.h"

#include <SDL3/SDL.h>

void app::update_look(const float dt) {
    const bool panel = god_.enabled && menu_.flow == startup_flow::touring;
    if (const std::optional<look_reload> reload = run_look_tuning(look_tuning_, look_tuning_keys_of(input_), panel, lighting_, dt)) {
        apply_look(*reload);
    }
}

void app::apply_look(const look_reload& reload) {
    if (!renderer_.set_look(asset_root_, reload.next, reload.changes)) {
        SDL_Log("The reloaded look's shaders or targets failed to build");
    }
    lighting_ = reload.next.lighting;
    tape_style_ = reload.next.picture.tape;
    ui_lines_ = reload.next.picture.ui_lines;
    if (reload.changes.shadows) {
        tree_shadows_ = tree_shadow_cache{};
    }
    // Ground colours and the coarser ground are baked into the course's meshes, which only loading
    // a course builds: the tour loads its course again, a round shows them
    // from the next course.
    if (reload.changes.ground && menu_.flow == startup_flow::touring) {
        const std::string place_id = game_.place.id;
        const auto start = std::chrono::steady_clock::now();
        if (enter_place(game_, place_id)) { course_load_ms_ = elapsed_milliseconds(start); }
    }
}
