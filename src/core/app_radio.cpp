// The cart radio in the app: its folder opened from settings, my clicks and
// holds on its face from either seat, the cart it plays from and its face.
#include "core/app.h"
#include "core/cart_radio.h"
#include "core/media_keys.h"
#include "game/golf_cart.h"
#include "game/settings.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <system_error>
#include <glm/gtc/matrix_transform.hpp>

namespace {
// The folder as a file URL, its spaces and the URL's own marks escaped.
std::string folder_url(const std::filesystem::path& folder) {
    std::string url = "file:///";
    for (const char c : folder.generic_u8string()) {
        if (c == ' ' || c == '%' || c == '#' || c == '?') {
            constexpr const char* hex = "0123456789ABCDEF";
            const auto byte = static_cast<unsigned char>(c);
            url += '%';
            url += hex[byte >> 4];
            url += hex[byte & 0xF];
        } else if (!(c == '/' && url.size() == 8)) {
            url += c;
        }
    }
    return url;
}
}

void app::open_music_folder() const {
    std::error_code error;
    std::filesystem::create_directories(music_folder_, error);
    if (error) {
        SDL_Log("Cannot make the music folder %s: %s", music_folder_.u8string().c_str(), error.message().c_str());
    }
    if (!SDL_OpenURL(folder_url(music_folder_).c_str())) {
        SDL_Log("Cannot open the music folder %s: %s", music_folder_.u8string().c_str(), SDL_GetError());
    }
}

void app::stop_radio() {
    audio_.radio().stop();
    audio_.radio().set_position(std::nullopt);
    radio_cart_.reset();
    radio_hold_.reset();
}

void app::update_radio(render_data& data, const float dt) {
    const bool seated = game_.ride && !game_.ride->step;
    const auto cart_of = [&data](const std::uint64_t owner) {
        return std::find_if(data.carts.begin(), data.carts.end(), [owner](const render_cart& cart) { return cart.owner == owner; });
    };

    radio_stream& radio = audio_.radio();

    // The control under the freed cursor on the radio of the cart I sit in.
    std::optional<radio_control> control;
    if (seated && effect_cursor_.freed) {
        const auto cart = cart_of(game_.ride->owner);
        const auto model = cart != data.carts.end() ? props_.find(cart->model) : props_.end();
        int width = 1;
        int height = 1;
        SDL_GetWindowSize(window_.sdl_window(), &width, &height);
        const float aspect = static_cast<float>(width) / static_cast<float>(std::max(1, height));
        if (model != props_.end()) {
            const glm::mat4 view_proj =
                glm::perspective(glm::radians(std::max(1.0f, data.camera_fov_degrees)), aspect, 0.1f, 1000.0f) *
                glm::lookAt(data.camera_position, data.camera_target, glm::vec3(0.0f, 1.0f, 0.0f));
            control = radio_control_at(view_proj, cart_frame(*cart), model->second, mouse_clip_position(input_, width, height), aspect);
        }
    }

    const auto skip = [&radio](const radio_control skipped) {
        if (skipped == radio_control::next) {
            radio.next();
            send_media_key(media_key::next);
        } else {
            radio.back();
            send_media_key(media_key::previous);
        }
    };

    if (control && input_.mouse_left.pressed) {
        radio_cart_ = game_.ride->owner;
        const setting_definition& volume = *find_setting(content_.settings, setting_radio_volume);
        switch (*control) {
        case radio_control::play:
            if (radio.state().playing) {
                radio.stop();
            } else {
                radio.set_folder(music_folder_);
                radio.play();
            }
            send_media_key(media_key::play_pause);
            break;
        // A tap skips when let go; a hold searches the song instead.
        case radio_control::next:
        case radio_control::back:
            if (radio.search()) {
                radio_hold_ = radio_hold{*control};
            } else {
                skip(*control);
            }
            break;
        case radio_control::mix:
            radio.set_mix(!radio.state().mix);
            break;
        case radio_control::volume_down:
        case radio_control::volume_up:
            menu_.settings = adjust_setting(menu_.settings, volume, *control == radio_control::volume_up ? 1 : -1);
            apply_settings(true);
            break;
        }
    }

    if (radio_hold_ && radio.search()) {
        const radio_hold_step step =
            step_radio_hold(*radio_hold_, *radio.search(), input_.mouse_left.is_down, control == radio_hold_->control, dt);
        if (step.skip) {
            skip(radio_hold_->control);
        }
        if (step.seek_seconds != 0.0f) {
            radio.seek_by(step.seek_seconds);
        }
        radio_hold_ = step.hold;
    }

    // Heard from the cart it plays from while that cart is in the world.
    if (radio_cart_) {
        const auto cart = cart_of(*radio_cart_);
        const auto model = cart != data.carts.end() ? props_.find(cart->model) : props_.end();
        if (model == props_.end()) {
            stop_radio();
        } else {
            audio_.radio().set_position(glm::vec3(cart_frame(*cart) * glm::vec4(model->second.point("radio_display_center"), 1.0f)));
        }
    }

    // My radio's face, on the cart it plays from or else the one I sit in.
    const std::optional<std::uint64_t> shown = radio_cart_ ? radio_cart_
        : seated ? std::optional<std::uint64_t>(game_.ride->owner) : std::nullopt;
    const auto cart = shown ? cart_of(*shown) : data.carts.end();
    const auto model = cart != data.carts.end() ? props_.find(cart->model) : props_.end();
    if (model == props_.end()) {
        return;
    }
    const bool searching = radio_hold_ && radio.search() && radio_searching(*radio_hold_, *radio.search());
    const std::string line = radio_face_line(radio.state(), text_, searching);
    radio_line_seconds_ = line == radio_line_ ? radio_line_seconds_ + dt : 0.0f;
    radio_line_ = line;
    cart->radio = radio_face(text_.font, line, radio_face_columns(model->second, text_.font.height), radio_line_seconds_);
}
