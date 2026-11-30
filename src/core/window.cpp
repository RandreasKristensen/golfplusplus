#include "core/window.h"

#include <SDL3/SDL.h>

#include "renderer/gl_loader.h"

namespace {
void set_window_icon(SDL_Window* window, const std::string& icon_path) {
    SDL_Surface* icon = SDL_LoadBMP(icon_path.c_str());
    if (icon == nullptr) {
        SDL_Log("Window icon %s not loaded: %s", icon_path.c_str(), SDL_GetError());
        return;
    }

    SDL_SetWindowIcon(window, icon);
    SDL_DestroySurface(icon);
}
}

bool window::init(const char* title, const int width, const int height, const bool vsync, const std::string& icon_path, const bool hidden) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    // Windows are centred and shown unless asked to stay hidden.
    const SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, width);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER,
                          SDL_WINDOW_OPENGL | (hidden ? SDL_WINDOW_HIDDEN : 0) | SDL_WINDOW_RESIZABLE);
    window_ = SDL_CreateWindowWithProperties(properties);
    SDL_DestroyProperties(properties);

    if (!window_) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        shutdown();
        return false;
    }

    set_window_icon(window_, icon_path);

    gl_context_ = SDL_GL_CreateContext(window_);
    if (!gl_context_) {
        SDL_Log("SDL_GL_CreateContext failed: %s", SDL_GetError());
        shutdown();
        return false;
    }

    // Swap interval 0 (profiling only) lets frames run past the display
    // refresh so frame times are the renderer's, not the monitor's.
    const int requested_swap_interval = vsync ? 1 : 0;
    if (!SDL_GL_SetSwapInterval(requested_swap_interval)) {
        SDL_Log("SDL_GL_SetSwapInterval(%d) failed: %s", requested_swap_interval, SDL_GetError());
    }
    SDL_Log("vsync %s (swap interval %d)", vsync ? "on" : "off (GOLFPP_VSYNC)", swap_interval());

    if (!load_gl_functions()) {
        SDL_Log("OpenGL loader init failed.");
        shutdown();
        return false;
    }

    const GLubyte* version = glGetString(GL_VERSION);
    if (version) {
        SDL_Log("OpenGL %s", version);
    }

    return true;
}

void window::shutdown() {
    if (gl_context_) {
        SDL_GL_DestroyContext(gl_context_);
        gl_context_ = nullptr;
    }

    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }

    SDL_Quit();
}

void window::swap() {
    if (window_) {
        SDL_GL_SwapWindow(window_);
    }
}

int window::swap_interval() const {
    int interval = 0;
    if (!SDL_GL_GetSwapInterval(&interval)) {
        SDL_Log("SDL_GL_GetSwapInterval failed: %s", SDL_GetError());
    }
    return interval;
}

// No fullscreen mode set: SDL3 fills the desktop borderless.
void window::set_fullscreen(const bool fullscreen) {
    if (window_ && !SDL_SetWindowFullscreen(window_, fullscreen)) {
        SDL_Log("SDL_SetWindowFullscreen failed: %s", SDL_GetError());
    }
}
