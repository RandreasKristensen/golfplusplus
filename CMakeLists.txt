cmake_minimum_required(VERSION 3.25)
project(golfpp VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GOLFPP_BUILD_TESTS "Build tests" OFF)
# Online play: the Rust bridge to the SpacetimeDB server (net/client_bridge),
# built with cargo. Off, the game is offline only and needs no Rust.
option(GOLFPP_NET "Build online play (needs Rust and cargo)" ON)
# Players' builds (tooling/release) open no console window; startup errors
# are then only in SDL's log, so development builds keep the console.
option(GOLFPP_NO_CONSOLE "Build golf++ without a console window (Windows)" OFF)

# Builds leave room to playtest alongside: compiles and cargo take a quarter
# of the logical cores and one link runs at a time (links are the
# memory-hungry step).
cmake_host_system_information(RESULT GOLFPP_LOGICAL_CORES QUERY NUMBER_OF_LOGICAL_CORES)
math(EXPR GOLFPP_QUARTER_CORES "(${GOLFPP_LOGICAL_CORES} + 3) / 4")
set(GOLFPP_COMPILE_JOBS "" CACHE STRING "Parallel compile jobs (empty: a quarter of the logical cores)")
if (GOLFPP_COMPILE_JOBS)
    set(GOLFPP_BUILD_JOBS ${GOLFPP_COMPILE_JOBS})
else()
    set(GOLFPP_BUILD_JOBS ${GOLFPP_QUARTER_CORES})
endif()
set_property(GLOBAL PROPERTY JOB_POOLS golfpp_compile=${GOLFPP_BUILD_JOBS} golfpp_link=1)
set(CMAKE_JOB_POOL_COMPILE golfpp_compile)
set(CMAKE_JOB_POOL_LINK golfpp_link)

# --- Third-party -------------------------------------------------------------

# MSYS2's SDL3_mixer config looks up its codec libraries (opus, wavpack, ...)
# by plain name, which CMake only finds under the compiler's prefix.
get_filename_component(GOLFPP_TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
if (MINGW)
    list(APPEND CMAKE_PREFIX_PATH "${GOLFPP_TOOLCHAIN_BIN}/..")
endif()

find_package(SDL3 REQUIRED)
find_package(OpenGL REQUIRED)

# Releases link SDL3 and SDL3_mixer statically (tooling/release/build_deps.sh),
# so players need neither installed; development builds use the system ones.
if (TARGET SDL3::SDL3)
    set(GOLFPP_SDL3 SDL3::SDL3)
elseif (TARGET SDL3::SDL3-static)
    set(GOLFPP_SDL3 SDL3::SDL3-static)
else()
    set(GOLFPP_SDL3 SDL3::SDL3-shared)
endif()

find_package(SDL3_mixer QUIET)
if (TARGET SDL3_mixer::SDL3_mixer)
    set(GOLFPP_SDL3_MIXER SDL3_mixer::SDL3_mixer)
elseif (TARGET SDL3_mixer::SDL3_mixer-static)
    set(GOLFPP_SDL3_MIXER SDL3_mixer::SDL3_mixer-static)
elseif (TARGET SDL3_mixer::SDL3_mixer-shared)
    set(GOLFPP_SDL3_MIXER SDL3_mixer::SDL3_mixer-shared)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL3_MIXER REQUIRED IMPORTED_TARGET sdl3-mixer)
    set(GOLFPP_SDL3_MIXER PkgConfig::SDL3_MIXER)
endif()

find_package(glm CONFIG REQUIRED)
find_package(Threads REQUIRED)

# Vendored header-only libraries (nlohmann/json, doctest) are SYSTEM so their
# warnings stay out of ours.
add_library(golfpp-third-party INTERFACE)
target_include_directories(golfpp-third-party SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/vendor)
target_link_libraries(golfpp-third-party INTERFACE glm::glm)

# The test preset makes warnings errors, so the build stays warning-free on
# every compiler a release is built with; other builds only warn, so a newer
# compiler's new warning never stops one.
option(GOLFPP_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
add_library(golfpp-warnings INTERFACE)
if (MSVC)
    target_compile_options(golfpp-warnings INTERFACE /W4 $<$<BOOL:${GOLFPP_WARNINGS_AS_ERRORS}>:/WX>)
else()
    target_compile_options(golfpp-warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow
        $<$<BOOL:${GOLFPP_WARNINGS_AS_ERRORS}>:-Werror>)
endif()

file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets" GOLFPP_ASSETS_DIR)

# Every library below is free of SDL and OpenGL so tests can link it without a
# window. Only the golfpp executable touches SDL/GL.
# Shots must land in the same place here and in the server module
# (server/golfpp_module), so floating point is never fused into FMAs.
add_library(golfpp-determinism INTERFACE)
if (NOT MSVC)
    target_compile_options(golfpp-determinism INTERFACE -ffp-contract=off)
endif()

function(golfpp_library name)
    add_library(${name} STATIC ${ARGN})
    target_include_directories(${name} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(${name} PUBLIC golfpp-third-party PRIVATE golfpp-warnings golfpp-determinism)
endfunction()

# Pure functional zone: see AGENTS.md.
golfpp_library(golfpp-physics
    src/physics/ball_physics.cpp
    src/physics/collision.cpp
    src/physics/det_math.cpp
    src/physics/flight_model.cpp
    src/physics/cup.cpp
    src/physics/ground_contact.cpp
    src/physics/turf_contact.cpp
    src/physics/ground_mesh.cpp
    src/physics/surface_index.cpp
    src/physics/ground_pad.cpp
    src/physics/impact.cpp
    src/physics/land_relief.cpp
    src/physics/launch.cpp
    src/physics/material_zone.cpp
    src/physics/terrain.cpp
    src/physics/body_collision.cpp
    src/physics/cart_dynamics.cpp
    src/physics/cart_rollover.cpp
    src/physics/solid.cpp
    src/physics/wind.cpp
)

golfpp_library(golfpp-profiling
    src/profiling/process_memory.cpp
    src/profiling/profiling.cpp
)

golfpp_library(golfpp-game
    src/game/address_play.cpp
    src/game/address_view.cpp
    src/game/asset_resolver.cpp
    src/game/bag_place.cpp
    src/game/cart_seats.cpp
    src/game/content_files.cpp
    src/game/content_hash.cpp
    src/game/course_loader.cpp
    src/game/course_session.cpp
    src/game/course_world_loader.cpp
    src/game/delivery.cpp
    src/game/effects.cpp
    src/game/effect_catalog.cpp
    src/game/effect_shelf.cpp
    src/game/effect_text.cpp
    src/game/game_content.cpp
    src/game/game_walking.cpp
    src/game/ball_lift.cpp
    src/game/game_state.cpp
    src/game/interactables.cpp
    src/game/dap_rules.cpp
    src/game/social_dap.cpp
    src/game/place_entry.cpp
    src/game/my_balls.cpp
    src/game/hub_session.cpp
    src/game/boarding.cpp
    src/game/hub_flow.cpp
    src/game/my_balls_rules.cpp
    src/game/hub_loader.cpp
    src/game/hub_scene.cpp
    src/game/body_contact.cpp
    src/game/golf_cart.cpp
    src/game/bag_handling.cpp
    src/game/bag_sync.cpp
    src/game/golf_bag.cpp
    src/game/gear_paint.cpp
    src/game/golfer.cpp
    src/game/group_round.cpp
    src/game/hole_loader.cpp
    src/game/item_catalog.cpp
    src/game/json_edit.cpp
    src/game/loadout.cpp
    src/game/model_kinds.cpp
    src/game/floodlights.cpp
    src/game/cart_path.cpp
    src/game/hole_sign.cpp
    src/game/way_sign.cpp
    src/game/tee_box.cpp
    src/game/json_util.cpp
    src/game/lighting_loader.cpp
    src/game/lighting_numbers.cpp
    src/game/look_reload.cpp
    src/game/sun_lighting.cpp
    src/game/mode_dispatch.cpp
    src/game/online_play.cpp
    src/game/motion_sync.cpp
    src/game/movement_step.cpp
    src/game/fallen_body.cpp
    src/game/knockout.cpp
    src/game/lightning_play.cpp
    src/game/sent_setup.cpp
    src/game/sync_reconciliation.cpp
    src/game/cart_prediction.cpp
    src/game/picture_loader.cpp
    src/game/visual_tour_loader.cpp
    src/game/pixel_font_data.cpp
    src/game/area_solids.cpp
    src/game/area_surface.cpp
    src/game/play_area.cpp
    src/game/tree_season.cpp
    src/game/tree_looks.cpp
    src/game/progress_rules.cpp
    src/game/statistics.cpp
    src/game/achievements.cpp
    src/game/progression.cpp
    src/game/rangefinder.cpp
    src/game/green_read.cpp
    src/game/pacing.cpp
    src/game/sight_line.cpp
    src/game/radio_playlist.cpp
    src/game/remote_players.cpp
    src/game/ride_sync.cpp
    src/game/reward_rules.cpp
    src/game/skill_catalog.cpp
    src/game/pixel_icon.cpp
    src/game/round_state.cpp
    src/game/save_data.cpp
    src/game/save_manager.cpp
    src/game/settings.cpp
    src/game/scorecard.cpp
    src/game/shot_ability.cpp
    src/game/shot_dice.cpp
    src/game/vignette_strength.cpp
    src/game/ball_hit_rules.cpp
    src/game/lightning_rules.cpp
    src/game/shot_number.cpp
    src/game/shot_setup.cpp
    src/game/shot_simulation.cpp
    src/game/flight_cursor.cpp
    src/game/ball_flight.cpp
    src/game/ball_contact.cpp
    src/game/contact_settle.cpp
    src/game/contact_prediction.cpp
    src/game/contact_play.cpp
    src/game/mover_path.cpp
    src/game/step_timeline.cpp
    src/game/shot_snapshot.cpp
    src/game/sky_clock.cpp
    src/game/weather.cpp
    src/game/weather_lighting.cpp
    src/game/string_table.cpp
    src/game/swing.cpp
    src/game/text_assets.cpp
    src/game/prop_loader.cpp
    src/game/text_style.cpp
    src/game/tuning_loader.cpp
    src/game/tuning_panel.cpp
    src/game/utf8.cpp
    src/game/walking.cpp
    src/game/world_sounds.cpp
)
target_link_libraries(golfpp-game PUBLIC golfpp-physics golfpp-profiling)
target_compile_definitions(golfpp-game PRIVATE GOLFPP_ASSETS_DIR="${GOLFPP_ASSETS_DIR}")

# GL-free render data: overlay/menu drawing, world marker and cart batches,
# culling, camera blending. The GL side lives in the executable.
golfpp_library(golfpp-render-data
    src/renderer/bmp_image.cpp
    src/renderer/camera_local.cpp
    src/renderer/camera_transition.cpp
    src/renderer/bag_batch.cpp
    src/renderer/cart_batch.cpp
    src/renderer/control_icons.cpp
    src/renderer/effect_icons.cpp
    src/renderer/effect_shelf_layout.cpp
    src/renderer/effect_shelf_overlay.cpp
    src/renderer/vignette_overlay.cpp
    src/renderer/course_map_card.cpp
    src/renderer/course_map_layout.cpp
    src/renderer/course_map_overlay.cpp
    src/renderer/course_map_paint.cpp
    src/renderer/course_map_sheet.cpp
    src/renderer/held_props.cpp
    src/renderer/mesh_instance.cpp
    src/renderer/prop_batch.cpp
    src/renderer/prop_light.cpp
    src/renderer/scattered_light.cpp
    src/renderer/prop_pieces.cpp
    src/renderer/frustum.cpp
    src/renderer/fence_batch.cpp
    src/renderer/floodlight_batch.cpp
    src/renderer/hole_sign_batch.cpp
    src/renderer/water_reflection.cpp
    src/renderer/water_crop.cpp
    src/renderer/water_batch.cpp
    src/renderer/grass_bake.cpp
    src/renderer/grass_baker.cpp
    src/renderer/grass_cache.cpp
    src/renderer/grass_distance.cpp
    src/renderer/grass_pack.cpp
    src/renderer/grass_tile_backing.cpp
    src/renderer/grass_field.cpp
    src/renderer/grass_tile_cache.cpp
    src/renderer/grass_tiles.cpp
    src/renderer/tree_skeleton.cpp
    src/renderer/tree_model.cpp
    src/renderer/falling_leaf.cpp
    src/renderer/flight_ribbon.cpp
    src/renderer/flagstick_shadow.cpp
    src/renderer/scene_capture.cpp
    src/renderer/hole_sign_face.cpp
    src/renderer/map_ink.cpp
    src/renderer/god_menu_overlay.cpp
    src/renderer/hud_overlay.cpp
    src/renderer/book_overlay.cpp
    src/renderer/pixel_icon_draw.cpp
    src/renderer/shot_number_overlay.cpp
    src/renderer/osd_overlay.cpp
    src/renderer/solid_outline.cpp
    src/renderer/hud_panel.cpp
    src/renderer/menu_overlay.cpp
    src/renderer/online_overlay.cpp
    src/renderer/overlay_batch.cpp
    src/renderer/overlay_raster.cpp
    src/renderer/picture_size.cpp
    src/renderer/pixel_font.cpp
    src/renderer/primitive_mesh.cpp
    src/renderer/rangefinder_overlay.cpp
    src/renderer/render_mesh_chunks.cpp
    src/renderer/chunk_thinner.cpp
    src/renderer/render_mesh_lod.cpp
    src/renderer/dap_pose.cpp
    src/renderer/remote_avatar_batch.cpp
    src/renderer/lying_body.cpp
    src/renderer/render_tree.cpp
    src/renderer/scene_lights.cpp
    src/renderer/lamp_shadows.cpp
    src/renderer/scorecard_overlay.cpp
    src/renderer/shadow_casters.cpp
    src/renderer/prop_frame.cpp
    src/renderer/marker_scene.cpp
    src/renderer/caster_index.cpp
    src/renderer/shadow_map_fit.cpp
    src/renderer/swing_club.cpp
    src/renderer/shader_source.cpp
    src/renderer/sky_visibility.cpp
    src/renderer/terrain_palette.cpp
    src/renderer/cart_path_mesh.cpp
    src/renderer/terrain_render_mesh.cpp
    src/renderer/text_input.cpp
    src/renderer/ui_rect.cpp
    src/renderer/vcr_overlay.cpp
    src/renderer/xp_drop_layout.cpp
    src/renderer/world_bolt.cpp
    src/renderer/world_marker_batch.cpp
)
target_link_libraries(golfpp-render-data PUBLIC golfpp-game)

# The game's side of online play (src/net): plain C++ over the bridge's C
# API. The game links the real bridge; tests link a fake one.
golfpp_library(golfpp-net
    src/net/net_client.cpp
    src/net/online_config.cpp
    src/net/room_rows.cpp
)
target_link_libraries(golfpp-net PUBLIC golfpp-game)

if (GOLFPP_NET)
    find_program(GOLFPP_CARGO cargo REQUIRED)
    set(GOLFPP_BRIDGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/net/client_bridge")
    set(GOLFPP_BRIDGE_TARGET_DIR "${CMAKE_BINARY_DIR}/client_bridge")
    set(GOLFPP_BRIDGE_CARGO_BUILD "${GOLFPP_CARGO}" build --release --manifest-path "${GOLFPP_BRIDGE_DIR}/Cargo.toml"
        --target-dir "${GOLFPP_BRIDGE_TARGET_DIR}" --jobs ${GOLFPP_BUILD_JOBS})
    # MinGW builds link the GNU Rust target; a macOS build links one library
    # for each of CMAKE_OSX_ARCHITECTURES, joined by lipo; other toolchains
    # use cargo's default.
    if (MINGW)
        set(GOLFPP_BRIDGE_RUST_TARGET x86_64-pc-windows-gnu)
        set(GOLFPP_BRIDGE_LIBRARY "${GOLFPP_BRIDGE_TARGET_DIR}/${GOLFPP_BRIDGE_RUST_TARGET}/release/libgolfpp_client_bridge.a")
        set(GOLFPP_BRIDGE_COMMANDS COMMAND ${GOLFPP_BRIDGE_CARGO_BUILD} --target ${GOLFPP_BRIDGE_RUST_TARGET})
    elseif (APPLE AND CMAKE_OSX_ARCHITECTURES)
        set(GOLFPP_BRIDGE_LIBRARY "${GOLFPP_BRIDGE_TARGET_DIR}/universal/libgolfpp_client_bridge.a")
        set(GOLFPP_BRIDGE_COMMANDS)
        set(GOLFPP_BRIDGE_ARCH_LIBRARIES)
        set(GOLFPP_BRIDGE_ENV)
        if (CMAKE_OSX_DEPLOYMENT_TARGET)
            set(GOLFPP_BRIDGE_ENV "MACOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
        endif()
        foreach (arch IN LISTS CMAKE_OSX_ARCHITECTURES)
            if (arch STREQUAL "arm64")
                set(rust_target aarch64-apple-darwin)
            else()
                set(rust_target ${arch}-apple-darwin)
            endif()
            list(APPEND GOLFPP_BRIDGE_COMMANDS COMMAND "${CMAKE_COMMAND}" -E env ${GOLFPP_BRIDGE_ENV}
                ${GOLFPP_BRIDGE_CARGO_BUILD} --target ${rust_target})
            list(APPEND GOLFPP_BRIDGE_ARCH_LIBRARIES "${GOLFPP_BRIDGE_TARGET_DIR}/${rust_target}/release/libgolfpp_client_bridge.a")
        endforeach()
        list(APPEND GOLFPP_BRIDGE_COMMANDS
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${GOLFPP_BRIDGE_TARGET_DIR}/universal"
            COMMAND lipo -create -output "${GOLFPP_BRIDGE_LIBRARY}" ${GOLFPP_BRIDGE_ARCH_LIBRARIES})
    else()
        set(GOLFPP_BRIDGE_LIBRARY "${GOLFPP_BRIDGE_TARGET_DIR}/release/${CMAKE_STATIC_LIBRARY_PREFIX}golfpp_client_bridge${CMAKE_STATIC_LIBRARY_SUFFIX}")
        set(GOLFPP_BRIDGE_COMMANDS COMMAND ${GOLFPP_BRIDGE_CARGO_BUILD})
    endif()
    file(GLOB_RECURSE GOLFPP_BRIDGE_SOURCES CONFIGURE_DEPENDS "${GOLFPP_BRIDGE_DIR}/src/*.rs")
    add_custom_command(
        OUTPUT "${GOLFPP_BRIDGE_LIBRARY}"
        ${GOLFPP_BRIDGE_COMMANDS}
        # cargo leaves an unchanged library's time alone; touch it so this
        # step does not run again on every build.
        COMMAND "${CMAKE_COMMAND}" -E touch "${GOLFPP_BRIDGE_LIBRARY}"
        DEPENDS ${GOLFPP_BRIDGE_SOURCES} "${GOLFPP_BRIDGE_DIR}/Cargo.toml" "${GOLFPP_BRIDGE_DIR}/Cargo.lock"
        COMMENT "Building the online client bridge (cargo)"
        USES_TERMINAL
        VERBATIM)
    add_custom_target(golfpp-client-bridge-build DEPENDS "${GOLFPP_BRIDGE_LIBRARY}")
    add_library(golfpp-client-bridge STATIC IMPORTED)
    set_target_properties(golfpp-client-bridge PROPERTIES IMPORTED_LOCATION "${GOLFPP_BRIDGE_LIBRARY}")
    add_dependencies(golfpp-client-bridge golfpp-client-bridge-build)
    if (WIN32)
        # What the Rust standard library, tokio, rustls and keyring need.
        set_property(TARGET golfpp-client-bridge PROPERTY INTERFACE_LINK_LIBRARIES
            ws2_32 userenv bcrypt ntdll secur32 crypt32 ncrypt advapi32 ole32 oleaut32 propsys runtimeobject credui)
    elseif (APPLE)
        set_property(TARGET golfpp-client-bridge PROPERTY INTERFACE_LINK_LIBRARIES
            "-framework CoreFoundation" "-framework Security" iconv)
    else()
        # TLS (OpenSSL) and the Secret Service (D-Bus).
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(GOLFPP_BRIDGE_SYSTEM REQUIRED IMPORTED_TARGET openssl dbus-1)
        set_property(TARGET golfpp-client-bridge PROPERTY INTERFACE_LINK_LIBRARIES
            PkgConfig::GOLFPP_BRIDGE_SYSTEM pthread dl m)
    endif()
endif()

# SDL-free app logic: startup options, menu flow, audio manifest.
golfpp_library(golfpp-app-logic
    src/audio/audio_manifest.cpp
    src/audio/radio_feed.cpp
    src/audio/sound_placement.cpp
    src/audio/underwater_filter.cpp
    src/audio/voice_pool.cpp
    src/core/god_menu.cpp
    src/core/cart_radio.cpp
    src/core/effect_cursor.cpp
    src/core/effect_shelf_frame.cpp
    src/core/input.cpp
    src/core/key_bindings.cpp
    src/core/light_frame.cpp
    src/core/look_tuning.cpp
    src/core/menu_controls.cpp
    src/core/progress_saver.cpp
    src/core/online_menus.cpp
    src/core/play_screen.cpp
    src/core/tee_book.cpp
    src/core/tee_book_list.cpp
    src/core/tee_book_text.cpp
    src/core/departure_board.cpp
    src/core/render_frame.cpp
    src/core/render_bodies.cpp
    src/core/render_gear.cpp
    src/core/render_online.cpp
    src/core/render_putting.cpp
    src/core/scene_signs.cpp
    src/core/settings_menu.cpp
    src/core/book.cpp
    src/core/book_pages.cpp
    src/core/titles.cpp
    src/core/sky_frame.cpp
    src/core/startup_flow.cpp
    src/core/visual_tour.cpp
    src/core/startup_options.cpp
    src/core/tape_tracking.cpp
    src/core/vcr_frame.cpp
    src/core/lightning_frame.cpp
    src/core/weather_frame.cpp
)
target_link_libraries(golfpp-app-logic PUBLIC golfpp-render-data Threads::Threads)
# The version the main menu shows: major.minor, and the patch when there is one.
set(GOLFPP_VERSION_SHOWN "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
if (PROJECT_VERSION_PATCH)
    string(APPEND GOLFPP_VERSION_SHOWN ".${PROJECT_VERSION_PATCH}")
endif()
target_compile_definitions(golfpp-app-logic PRIVATE GOLFPP_VERSION="${GOLFPP_VERSION_SHOWN}")

# app's side of online play: between the menus and the network client.
golfpp_library(golfpp-online-session
    src/core/online_session.cpp
)
target_link_libraries(golfpp-online-session PUBLIC golfpp-app-logic golfpp-net)

add_executable(golfpp
    src/audio/audio_engine.cpp
    src/audio/radio_stream.cpp
    src/core/app.cpp
    src/core/app_loop.cpp
    src/core/app_benchmark.cpp
    src/core/benchmark_driver.cpp
    src/core/benchmark_csv.cpp
    src/core/app_hub.cpp
    src/core/app_radio.cpp
    src/core/media_keys.cpp
    src/core/app_scene.cpp
    src/core/app_look.cpp
    src/core/app_capture.cpp
    src/core/event_loop.cpp
    src/core/main.cpp
    src/core/screenshot.cpp
    src/core/window.cpp
    src/renderer/backdrop_pass.cpp
    src/renderer/blob_shadow_renderer.cpp
    src/renderer/camcorder_pass.cpp
    src/renderer/dynamic_buffer.cpp
    src/renderer/instance_meshes.cpp
    src/renderer/framebuffer.cpp
    src/renderer/gl_loader.cpp
    src/renderer/gl_timer.cpp
    src/renderer/gl_storage.cpp
    src/renderer/fence_renderer.cpp
    src/renderer/floodlight_renderer.cpp
    src/renderer/hole_sign_renderer.cpp
    src/renderer/course_map_renderer.cpp
    src/renderer/lighting_uniforms.cpp
    src/renderer/reflection_pass.cpp
    src/renderer/water_renderer.cpp
    src/renderer/grass_renderer.cpp
    src/renderer/grass_tile_store.cpp
    src/renderer/eyepiece_pass.cpp
    src/renderer/overlay_pass.cpp
    src/renderer/prop_renderer.cpp
    src/renderer/renderer_scene.cpp
    src/renderer/renderer_static.cpp
    src/renderer/renderer_frame.cpp
    src/renderer/renderer.cpp
    src/renderer/renderer_look.cpp
    src/renderer/shader.cpp
    src/renderer/shadow_map_pass.cpp
    src/renderer/lamp_shadow_pass.cpp
    src/renderer/sun_shaft_pass.cpp
    src/renderer/tape_pass.cpp
    src/renderer/terrain_renderer.cpp
    src/renderer/texture.cpp
    src/renderer/tree_impostor_renderer.cpp
    src/renderer/tree_renderer.cpp
    src/renderer/falling_leaf_renderer.cpp
    src/renderer/tv_pass.cpp
    src/renderer/weather_renderer.cpp
    src/renderer/world_bolt_renderer.cpp
    src/renderer/world_marker_renderer.cpp
)
set_target_properties(golfpp PROPERTIES OUTPUT_NAME "golf++")
target_compile_definitions(golfpp PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(golfpp PRIVATE
    golfpp-app-logic
    golfpp-warnings
    ${GOLFPP_SDL3}
    ${GOLFPP_SDL3_MIXER}
    OpenGL::GL
)
if (WIN32)
    target_sources(golfpp PRIVATE src/platform/windows/golfpp.rc)
endif()
if (WIN32 AND GOLFPP_NO_CONSOLE)
    set_target_properties(golfpp PROPERTIES WIN32_EXECUTABLE ON)
endif()
if (APPLE)
    # golf++.app. Its icon is the window icon, made into an .icns by macOS's
    # own sips and iconutil.
    set(GOLFPP_ICON_BMP "${CMAKE_CURRENT_SOURCE_DIR}/assets/interface/icons/golfpp-icon.bmp")
    set(GOLFPP_ICONSET "${CMAKE_BINARY_DIR}/golfpp.iconset")
    set(GOLFPP_ICNS "${CMAKE_BINARY_DIR}/golfpp.icns")
    set(GOLFPP_ICON_COMMANDS COMMAND "${CMAKE_COMMAND}" -E make_directory "${GOLFPP_ICONSET}")
    foreach (icon IN ITEMS 16x16:16 16x16@2x:32 32x32:32 32x32@2x:64 128x128:128 128x128@2x:256 256x256:256)
        string(REPLACE ":" ";" icon_parts "${icon}")
        list(GET icon_parts 0 icon_name)
        list(GET icon_parts 1 icon_pixels)
        list(APPEND GOLFPP_ICON_COMMANDS COMMAND sips -s format png -z ${icon_pixels} ${icon_pixels}
            "${GOLFPP_ICON_BMP}" --out "${GOLFPP_ICONSET}/icon_${icon_name}.png")
    endforeach()
    add_custom_command(
        OUTPUT "${GOLFPP_ICNS}"
        ${GOLFPP_ICON_COMMANDS}
        COMMAND iconutil -c icns -o "${GOLFPP_ICNS}" "${GOLFPP_ICONSET}"
        DEPENDS "${GOLFPP_ICON_BMP}"
        VERBATIM)
    target_sources(golfpp PRIVATE "${GOLFPP_ICNS}")
    set_source_files_properties("${GOLFPP_ICNS}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(golfpp PROPERTIES
        MACOSX_BUNDLE ON
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/macos/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
endif()
if (GOLFPP_NET)
    # The bridge after golfpp-net, which calls it: static libraries link in order.
    target_link_libraries(golfpp PRIVATE golfpp-online-session golfpp-net golfpp-client-bridge)
    target_compile_definitions(golfpp PRIVATE GOLFPP_NET=1)
endif()

# Hits the bag through the game's own simulation and prints what each shot
# did (tooling/shot_lab).
add_executable(golfpp-shot-lab EXCLUDE_FROM_ALL tooling/shot_lab/shot_lab_main.cpp)
target_link_libraries(golfpp-shot-lab PRIVATE golfpp-game golfpp-warnings)
target_compile_definitions(golfpp-shot-lab PRIVATE GOLFPP_ASSETS_DIR="${GOLFPP_ASSETS_DIR}")

# Prop inspection uses the executable's actual GL renderer and recording pipeline.
get_target_property(GOLFPP_GL_SOURCES golfpp SOURCES)
list(FILTER GOLFPP_GL_SOURCES INCLUDE REGEX "^src/renderer/")
add_executable(golfpp-preview-prop EXCLUDE_FROM_ALL
    tooling/art/preview_prop/preview_prop_main.cpp
    src/core/window.cpp src/core/screenshot.cpp ${GOLFPP_GL_SOURCES})
target_compile_definitions(golfpp-preview-prop PRIVATE SDL_MAIN_HANDLED GOLFPP_ASSETS_DIR="${GOLFPP_ASSETS_DIR}")
target_link_libraries(golfpp-preview-prop PRIVATE golfpp-app-logic golfpp-warnings ${GOLFPP_SDL3} OpenGL::GL)

# Rendered checks of the picture through the same GL renderer (tooling/picture_check).
add_executable(golfpp-picture-check EXCLUDE_FROM_ALL
    tooling/picture_check/picture_check_main.cpp
    tooling/picture_check/check_support.cpp
    tooling/picture_check/grass_check.cpp
    tooling/picture_check/grass_ground_check.cpp
    tooling/picture_check/grass_pond_check.cpp
    tooling/picture_check/grass_horizon_check.cpp
    tooling/picture_check/grass_motion_check.cpp
    tooling/picture_check/grass_tile_check.cpp
    tooling/picture_check/picture_rig.cpp
    tooling/picture_check/water_check.cpp
    tooling/picture_check/water_scene_check.cpp
    tooling/picture_check/water_crop_check.cpp
    tooling/picture_check/tree_check.cpp
    tooling/picture_check/tree_season_check.cpp
    tooling/picture_check/shadow_receiver_check.cpp
    tooling/picture_check/tree_image_check.cpp
    tooling/picture_check/turf_review_check.cpp
    tooling/picture_check/crowd_review_check.cpp
    tooling/picture_check/dap_review_check.cpp
    tooling/picture_check/pond_review_check.cpp
    tooling/picture_check/blip_sweep_check.cpp
    tooling/picture_check/capture_replay_check.cpp
    tooling/picture_check/eyepiece_check.cpp
    tooling/picture_check/preset_check.cpp
    tooling/picture_check/terrain_lod_check.cpp
    tooling/picture_check/profile_check.cpp
    src/core/window.cpp ${GOLFPP_GL_SOURCES})
target_compile_definitions(golfpp-picture-check PRIVATE SDL_MAIN_HANDLED GOLFPP_ASSETS_DIR="${GOLFPP_ASSETS_DIR}"
    GOLFPP_BUILD_DIR="${CMAKE_BINARY_DIR}")
target_link_libraries(golfpp-picture-check PRIVATE golfpp-app-logic golfpp-warnings ${GOLFPP_SDL3} OpenGL::GL)

if (GOLFPP_NET)
    # A headless client that checks a running server (tooling/net/online_check).
    add_executable(golfpp-online-check EXCLUDE_FROM_ALL
        tooling/net/online_check/online_check_main.cpp
        tooling/net/online_check/check_runtime.cpp
        tooling/net/online_check/booking_checks.cpp
        tooling/net/online_check/practice_checks.cpp
        tooling/net/online_check/social_checks.cpp
        tooling/net/online_check/round_checks.cpp
        tooling/net/online_check/tee_book_timing.cpp)
    target_link_libraries(golfpp-online-check PRIVATE golfpp-net golfpp-client-bridge golfpp-warnings)
    target_compile_definitions(golfpp-online-check PRIVATE GOLFPP_ASSETS_DIR="${GOLFPP_ASSETS_DIR}")
endif()

# `cmake --install <build> --prefix <dir>`: everything a player's computer
# needs to run the game from <dir>, which tooling/release packs.
if (APPLE)
    # golf++.app, with assets/ in its Resources, where SDL_GetBasePath points.
    install(TARGETS golfpp BUNDLE DESTINATION .)
    install(DIRECTORY assets DESTINATION golf++.app/Contents/Resources)
elseif (WIN32)
    # The DLLs are whichever the exe loads from outside Windows, found at
    # install time next to the compiler: MinGW's runtime (a release links SDL
    # statically; a development build with MSYS2's SDL3 also gets its DLLs).
    if (POLICY CMP0207)
        cmake_policy(SET CMP0207 NEW)  # match the DLLs' paths with forward slashes
    endif()
    install(TARGETS golfpp RUNTIME_DEPENDENCY_SET golfpp-runtime RUNTIME DESTINATION .)
    install(RUNTIME_DEPENDENCY_SET golfpp-runtime
        DIRECTORIES "${GOLFPP_TOOLCHAIN_BIN}"
        PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-"
        POST_EXCLUDE_REGEXES "/[Ww][Ii][Nn][Dd][Oo][Ww][Ss]/"
        DESTINATION .)
    install(DIRECTORY assets DESTINATION .)
else()
    install(TARGETS golfpp RUNTIME DESTINATION .)
    install(DIRECTORY assets DESTINATION .)
endif()

if (GOLFPP_BUILD_TESTS)
    # The server module's plain C++ (server/golfpp_module/src), without the
    # SpacetimeDB parts, so tests check it natively against the game.
    add_library(golfpp-server-rules STATIC
        server/golfpp_module/src/account_rules.cpp
        server/golfpp_module/src/tee_rules.cpp
        server/golfpp_module/src/play_rules.cpp
        server/golfpp_module/src/cart_rules.cpp
        server/golfpp_module/src/movement_rules.cpp
        server/golfpp_module/src/hit_effect_rules.cpp
        server/golfpp_module/src/knockout_rules.cpp
        server/golfpp_module/src/lightning_check_rules.cpp
        server/golfpp_module/src/flight_rules.cpp
        server/golfpp_module/src/flight_codec.cpp
        server/golfpp_module/src/progress_rollup.cpp
        server/golfpp_module/src/server_content.cpp
    )
    target_include_directories(golfpp-server-rules PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/server/golfpp_module/src)
    target_link_libraries(golfpp-server-rules PUBLIC golfpp-game PRIVATE golfpp-warnings golfpp-determinism)

    add_executable(golfpp-tests
        tests/account_rules_tests.cpp
        tests/audio_manifest_tests.cpp
        tests/radio_tests.cpp
        tests/cart_radio_tests.cpp
        tests/sound_placement_tests.cpp
        tests/underwater_filter_tests.cpp
        tests/voice_pool_tests.cpp
        tests/shot_ability_tests.cpp
        tests/shot_number_tests.cpp
        tests/golf_bag_tests.cpp
        tests/bag_handling_tests.cpp
        tests/practice_tests.cpp
        tests/ball_lift_tests.cpp
        tests/my_balls_tests.cpp
        tests/osd_tests.cpp
        tests/flight_ribbon_tests.cpp
        tests/shot_snapshot_tests.cpp
        tests/ball_hit_tests.cpp
        tests/knockout_tests.cpp
        tests/lightning_tests.cpp
        tests/lying_body_tests.cpp
        tests/camera_transition_tests.cpp
        tests/cart_dynamics_tests.cpp
        tests/cart_path_tests.cpp
        tests/cart_path_mesh_tests.cpp
        tests/cart_tests.cpp
        tests/shared_carts_tests.cpp
        tests/content_tests.cpp
        tests/prop_tests.cpp
        tests/controls_tests.cpp
        tests/area_surface_tests.cpp
        tests/course_map_card_tests.cpp
        tests/course_map_sheet_tests.cpp
        tests/course_map_tests.cpp
        tests/course_tests.cpp
        tests/det_math_tests.cpp
        tests/dynamic_buffer_tests.cpp
        tests/static_cache_tests.cpp
        tests/fence_tests.cpp
        tests/flight_tests.cpp
        tests/impact_tests.cpp
        tests/lie_tests.cpp
        tests/floodlight_tests.cpp
        tests/gameplay_tests.cpp
        tests/god_menu_tests.cpp
        tests/hazard_tests.cpp
        tests/grass_field_tests.cpp
        tests/grass_oracle.cpp
        tests/grass_pack_tests.cpp
        tests/grass_cache_tests.cpp
        tests/grass_tile_tests.cpp
        tests/tree_season_tests.cpp
        tests/tree_model_tests.cpp
        tests/falling_leaf_tests.cpp
        tests/hole_sign_tests.cpp
        tests/effect_tests.cpp
        tests/effect_cursor_tests.cpp
        tests/effect_shelf_tests.cpp
        tests/effect_shelf_overlay_tests.cpp
        tests/xp_drop_layout_tests.cpp
        tests/item_tests.cpp
        tests/tee_box_tests.cpp
        tests/light_frame_tests.cpp
        tests/material_zone_tests.cpp
        tests/movement_tests.cpp
        tests/fake_stdb_bridge.cpp
        tests/mode_dispatch_tests.cpp
        tests/net_client_tests.cpp
        tests/interest_rules_tests.cpp
        tests/progress_rollup_tests.cpp
        tests/online_menus_tests.cpp
        tests/name_tag_zoom_tests.cpp
        tests/scene_capture_tests.cpp
        tests/social_dap_tests.cpp
        tests/hub_flow_tests.cpp
        tests/hub_built_tests.cpp
        tests/online_play_tests.cpp
        tests/live_world_tests.cpp
        tests/bag_sync_tests.cpp
        tests/scorecard_tests.cpp
        tests/sync_harness.cpp
        tests/sync_tests.cpp
        tests/online_session_tests.cpp
        tests/overlay_batch_tests.cpp
        tests/tee_rules_tests.cpp
        tests/play_rules_tests.cpp
        tests/physics_tests.cpp
        tests/swept_contact_tests.cpp
        tests/ball_contact_tests.cpp
        tests/contact_prediction_tests.cpp
        tests/flight_rules_tests.cpp
        tests/profiling_tests.cpp
        tests/progression_tests.cpp
        tests/statistics_tests.cpp
        tests/book_tests.cpp
        tests/save_persistence_tests.cpp
        tests/rangefinder_tests.cpp
        tests/putting_read_tests.cpp
        tests/render_culling_tests.cpp
        tests/render_lod_tests.cpp
        tests/terrain_vertex_tests.cpp
        tests/render_frame_tests.cpp
        tests/server_content_tests.cpp
        tests/shader_tests.cpp
        tests/scattered_light_tests.cpp
        tests/lamp_shadow_tests.cpp
        tests/look_tuning_tests.cpp
        tests/shadow_map_tests.cpp
        tests/shot_simulation_tests.cpp
        tests/sky_clock_tests.cpp
        tests/water_light_tests.cpp
        tests/water_crop_tests.cpp
        tests/weather_tests.cpp
        tests/weather_frame_tests.cpp
        tests/sky_visibility_tests.cpp
        tests/settings_tests.cpp
        tests/startup_flow_tests.cpp
        tests/visual_tour_tests.cpp
        tests/startup_options_tests.cpp
        tests/text_assets_tests.cpp
        tests/text_input_tests.cpp
        tests/text_layout_tests.cpp
        tests/utf8_tests.cpp
        tests/world_bolt_tests.cpp
        tests/world_marker_tests.cpp
    )
    set_target_properties(golfpp-tests PROPERTIES OUTPUT_NAME "golf++-tests")
    target_link_libraries(golfpp-tests PRIVATE golfpp-online-session golfpp-server-rules golfpp-determinism)
    target_include_directories(golfpp-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" GOLFPP_TEST_FIXTURES_DIR)
    file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src" GOLFPP_SOURCE_DIR)
    target_compile_definitions(golfpp-tests PRIVATE
        GOLFPP_ASSETS_DIR="${GOLFPP_ASSETS_DIR}"
        GOLFPP_TEST_FIXTURES_DIR="${GOLFPP_TEST_FIXTURES_DIR}"
        GOLFPP_SOURCE_DIR="${GOLFPP_SOURCE_DIR}"
    )
endif()
