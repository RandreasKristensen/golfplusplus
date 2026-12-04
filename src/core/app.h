#pragma once

// Owns everything (window, renderer, audio, content, game state) and runs the
// main loop. An optional callback receives each profiled iteration after GPU readback.

#include "audio/audio_engine.h"
#include "core/book.h"
#include "core/cart_radio.h"
#include "core/effect_cursor.h"
#include "core/god_menu.h"
#include "core/input.h"
#include "core/light_frame.h"
#include "core/look_tuning.h"
#include "core/progress_saver.h"
#include "core/render_gear.h"
#include "core/sky_frame.h"
#include "core/startup_flow.h"
#include "core/tee_book.h"
#include "core/startup_options.h"
#include "core/tape_tracking.h"
#include "core/visual_tour.h"
#include "core/weather_frame.h"
#include "core/window.h"
#include "game/game_content.h"
#include "game/game_state.h"
#include "game/lighting_loader.h"
#include "game/prop_loader.h"
#include "game/picture_loader.h"
#include "game/text_assets.h"
#include "profiling/profiling.h"
#include "renderer/camera_transition.h"
#include "renderer/course_map_sheet.h"
#include "renderer/fence_batch.h"
#include "renderer/hole_sign_batch.h"
#include "renderer/floodlight_batch.h"
#include "renderer/water_batch.h"
#include "renderer/render_data.h"
#include "renderer/render_mesh.h"
#include "renderer/renderer.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#if GOLFPP_NET
#include "core/online_session.h"
#endif

class benchmark_driver;

class app {
public:
    // False (after logging why) when the window, renderer or content fail.
    bool init(const startup_options& options);
    // A sink enables raw frame records independently of the profiler overlay.
    void run(const frame_profile_sink& sink = {});
    bool run_benchmark(const startup_options& options);
    void shutdown();

private:
    // A fresh state on the first course as the menu backdrop, keeping the
    // save, with the visual tour flying round it.
    bool reset_to_menu_backdrop();
    void return_to_menu();
    void show_golfer_settings();
    void save_progress();
    // Plays the menus' audio settings (music volume) and, when `write`,
    // saves them. make_frame reads the field of view every frame.
    void apply_settings(bool write);
    void update_menu(float dt, frame_profile* profile);
    void update_confirm_menu(frame_profile* profile);
    void advance_game(const game_input& input, float dt, frame_profile* profile);
    void update_round(float dt, frame_profile* profile);
    void update_hub_menu(float dt, frame_profile* profile);
    bool arrive_at_place(const std::string& place_id);
    void start_play(const startup_menu_result& result);
    // The visual tour on `course` from stop `first`; false when the course
    // fails to load.
    bool begin_tour(const course_definition& course, std::size_t first);
    void update_tour(float dt, frame_profile* profile);
    // The tour `dt` seconds on (`next`: on to its next stop) as drawn: its
    // camera, sky and weather, without the HUD.
    render_data tour_frame(float dt, bool next, frame_profile* profile);
    // The sky as drawn: the tour's while one runs, else sky_.
    sky_controls shown_sky() const;
    // How far a count of mouse movement turns the look this frame.
    float mouse_look_radians() const;
    // How online play is going for the menus; offline only without it.
    online_menu_status online_status() const;
    void carry_out(const std::vector<online_request>& requests);
    // Keeps an online round in its room: restarts it after a reconnect,
    // and leaves for the menus when the connection or the room is gone.
    void watch_online_round();
    // The round's sounds, heard from the camera as drawn this frame.
    void play_game_audio();
    // The cart radio (app_radio.cpp): the music folder opened from settings,
    // and in a round my clicks on its face from a seat, where it is heard
    // from and what its face shows in `data`; stopped when I leave.
    void open_music_folder() const;
    void update_radio(render_data& data, float dt);
    void stop_radio();
    static std::int64_t unix_now_ms();
    bool load_course(const course_definition& course);
    void refresh_render_meshes();
    double course_load_ms_ = 0;
    double course_bake_ms_ = 0;
    // lighting.json and picture.json reloaded when saved, and the F2 panel
    // (app_look.cpp).
    void update_look(float dt);
    void apply_look(const look_reload& reload);
    // `snap_camera` cuts to the live view instead of blending (menus);
    // `fixed_camera` cuts to its place and target instead (the visual tour).
    render_data make_frame(float dt, bool snap_camera, frame_profile* profile,
                           const std::optional<camera_view>& fixed_camera = std::nullopt);
    void present_frame(render_data& data, frame_profile* profile);
    // F9 in god mode: the view just drawn, saved to be drawn again
    // (renderer/scene_capture.h), with its faulty pixels (app_capture.cpp).
    void capture_scene(const render_data& data);

    benchmark_driver* benchmark_ = nullptr;  // owned by run_benchmark for the duration of run
    window window_;
    renderer renderer_;
    audio_engine audio_;
    input_state input_;
    effect_cursor_state effect_cursor_;  // the mouse freed to point at the effect shelf while walking
    book_view book_;  // the golfer's book (K)
    game_content content_;
    text_assets text_;
    startup_catalog catalog_;
    startup_flow_state menu_;
    tee_book_state tee_book_;
    game_state game_;
    progress_saver progress_saver_;
    std::filesystem::path settings_path_;
    std::filesystem::path music_folder_;  // the cart radio's songs (game/radio_playlist.h)
    std::filesystem::path grass_cache_dir_;  // empty: the grass field stays in memory

    // Presentation state, never read by game logic.
    camera_transition_state camera_transition_;
    std::uint64_t render_meshes_revision_ = 0;
    grass_field grass_field_;
    render_static_mesh terrain_render_mesh_;
    render_static_mesh material_overlay_render_mesh_;
    render_hole_signs hole_signs_;
    course_map_sheet course_map_;
    render_fences fences_;
    render_floodlights floodlights_;
    render_water water_;
    tree_shadow_cache tree_shadows_;
    blob_ground_memo blob_ground_;
    cart_fit_memo cart_fits_;
    tape_style tape_style_;
    int ui_lines_ = 0;  // the picture's UI size, which the course map's sheet is as fine as
    lighting_palette lighting_;
    std::string asset_root_;
    look_tuning_state look_tuning_;
    prop_catalog props_;  // assets/world/props
    sky_controls sky_;  // GOLFPP_GAME_TIME, the developer's scrub and the god menu's hour
    god_menu_state god_;
    tape_tracking_state tape_tracking_;
    weather_presentation weather_shown_;  // the weather as drawn, faded in and out
    visual_tour tour_;  // assets/picture/visual_tour.json
    std::optional<tour_state> touring_;  // the visual tour, or the menus' backdrop
    std::uint64_t last_present_ticks_ = 0;  // SDL ticks of the last frame shown
    std::optional<std::uint64_t> radio_cart_;  // whose cart my radio plays from: where I last pressed it
    std::optional<radio_hold> radio_hold_;  // back or next held on its face
    std::string radio_line_;  // what its face says, and for how long it has
    float radio_line_seconds_ = 0.0f;

#if GOLFPP_NET
    // Online play; updated every frame, menus included, so signing in runs
    // while they show.
    std::optional<online_session> online_;
#endif

    // Shown from the god menu (god_menu_state::show_profiler).
    profiler profiler_;
    bool running_ = false;
    // GOLFPP_SCREENSHOT: where to save the picture, empty when off.
    std::filesystem::path screenshot_path_;
    int frames_presented_ = 0;
};
