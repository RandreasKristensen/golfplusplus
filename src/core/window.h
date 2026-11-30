#pragma once

#include <SDL3/SDL.h>

#include <string>

// The SDL window and its OpenGL 3.3 core context.
class window {
public:
    // `vsync` maps to the GL swap interval (off only for profiling, see
    // core/startup_options.h). A missing icon is logged and ignored.
    bool init(const char* title, int width, int height, bool vsync, const std::string& icon_path, bool hidden = false);
    void shutdown();
    void swap();
    // The GL swap interval now in force (0 when it cannot be read).
    int swap_interval() const;
    // Borderless at the desktop's resolution, or back to the window.
    void set_fullscreen(bool fullscreen);

    SDL_Window* sdl_window() const { return window_; }

private:
    SDL_Window* window_ = nullptr;
    SDL_GLContext gl_context_ = nullptr;
};
