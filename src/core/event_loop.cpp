#include "core/event_loop.h"

#include <SDL3/SDL.h>

#include <cmath>

namespace {
button_state* button_for_scancode(input_state& input, const SDL_Scancode scancode) {
    switch (scancode) {
    case SDL_SCANCODE_UP:
        return &input.up;
    case SDL_SCANCODE_DOWN:
        return &input.down;
    case SDL_SCANCODE_LEFT:
        return &input.left;
    case SDL_SCANCODE_RIGHT:
        return &input.right;
    case SDL_SCANCODE_SPACE:
        return &input.space;
    case SDL_SCANCODE_LSHIFT:
        return &input.left_shift;
    case SDL_SCANCODE_RSHIFT:
        return &input.right_shift;
    case SDL_SCANCODE_LCTRL:
    case SDL_SCANCODE_RCTRL:
        return &input.ctrl;
    case SDL_SCANCODE_LALT:
    case SDL_SCANCODE_RALT:
        return &input.alt;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
        return &input.enter;
    case SDL_SCANCODE_TAB:
        return &input.tab;
    case SDL_SCANCODE_CAPSLOCK:
        return &input.caps_lock;
    case SDL_SCANCODE_BACKSPACE:
        return &input.backspace;
    case SDL_SCANCODE_ESCAPE:
        return &input.escape;
    case SDL_SCANCODE_W:
        return &input.key_w;
    case SDL_SCANCODE_A:
        return &input.key_a;
    case SDL_SCANCODE_S:
        return &input.key_s;
    case SDL_SCANCODE_D:
        return &input.key_d;
    case SDL_SCANCODE_G:
        return &input.key_g;
    case SDL_SCANCODE_F:
        return &input.key_f;
    case SDL_SCANCODE_R:
        return &input.key_r;
    case SDL_SCANCODE_B:
        return &input.key_b;
    case SDL_SCANCODE_C:
        return &input.key_c;
    case SDL_SCANCODE_M:
        return &input.key_m;
    case SDL_SCANCODE_1:
        return &input.key_1;
    case SDL_SCANCODE_2:
        return &input.key_2;
    case SDL_SCANCODE_K:
        return &input.key_k;
    case SDL_SCANCODE_Q:
        return &input.key_q;
    case SDL_SCANCODE_E:
        return &input.key_e;
    case SDL_SCANCODE_P:
        return &input.key_p;
    case SDL_SCANCODE_T:
        return &input.key_t;
    case SDL_SCANCODE_F1:
        return &input.key_f1;
    case SDL_SCANCODE_F2:
        return &input.key_f2;
    case SDL_SCANCODE_F9:
        return &input.key_f9;
    default:
        return nullptr;
    }
}

// SDL3 reports pointer positions and motion as floats; the game counts whole pixels.
int whole(const float value) {
    return static_cast<int>(std::lround(value));
}

void set_button(button_state& button, const bool down) {
    if (down && !button.is_down) {
        button.pressed = true;
    }
    if (!down && button.is_down) {
        button.released = true;
    }
    button.is_down = down;
}
}

input_state poll_events(const input_state& previous) {
    input_state input = next_frame_input(previous);
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
            input.quit_requested = true;
            break;
        case SDL_EVENT_TEXT_INPUT:
            input.text_typed += event.text.text;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            input.mouse_x = whole(event.motion.x);
            input.mouse_y = whole(event.motion.y);
            input.mouse_dx += event.motion.xrel;
            input.mouse_dy += event.motion.yrel;
            if (input.mouse_right.is_down) {
                input.right_drag_counts += std::abs(event.motion.xrel) + std::abs(event.motion.yrel);
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            input.wheel_steps += wheel_steps_away(event.wheel.integer_y, event.wheel.x, event.wheel.y,
                                                  event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED);
            input.wheel_x += event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.x : event.wheel.x;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == SDL_BUTTON_LEFT) {
                input.mouse_x = whole(event.button.x);
                input.mouse_y = whole(event.button.y);
                set_button(input.mouse_left, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            } else if (event.button.button == SDL_BUTTON_RIGHT) {
                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && !input.mouse_right.is_down) {
                    input.right_drag_counts = 0.0f;
                }
                set_button(input.mouse_right, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            } else if (event.button.button == SDL_BUTTON_MIDDLE) {
                set_button(input.mouse_middle, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            }
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (!event.key.repeat) {
                if (button_state* button = button_for_scancode(input, event.key.scancode)) {
                    set_button(*button, event.type == SDL_EVENT_KEY_DOWN);
                }
            }
            break;
        default:
            break;
        }
    }
    return input;
}

void set_mouse_captured(SDL_Window* window, const bool captured) {
    if (SDL_GetWindowRelativeMouseMode(window) == captured) {
        return;
    }
    if (!SDL_SetWindowRelativeMouseMode(window, captured)) {
        SDL_Log("SDL_SetWindowRelativeMouseMode failed: %s", SDL_GetError());
    }
}

void set_text_input_enabled(SDL_Window* window, const bool enabled) {
    if (enabled && !SDL_TextInputActive(window)) {
        SDL_StartTextInput(window);
    } else if (!enabled && SDL_TextInputActive(window)) {
        SDL_StopTextInput(window);
    }
}
