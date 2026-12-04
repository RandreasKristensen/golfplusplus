#pragma once

// The cart radio as I use it: the control on its face under the freed
// cursor (core/effect_cursor.h), projected through the camera as drawn, back
// and next tapped to skip or held to search, and what its display shows,
// scrolled when it is longer than the display. Its
// sound is audio/radio_stream.h; its model's points are the cart's
// (game/model_kinds.h). Pure, GL-free.

#include "audio/radio_stream.h"
#include "game/pixel_font_data.h"
#include "game/prop_loader.h"
#include "game/text_assets.h"
#include "renderer/cart_batch.h"

#include <optional>
#include <string>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

enum class radio_control {
    back,
    play,  // starts and stops
    next,
    mix,   // a mix or in order
    volume_down,  // the knob's half on the seat's left
    volume_up
};

// The control of the radio on `cart` (the cart's frame in the world, model
// `model`) that `cursor` (overlay clip space) is on, seen through
// `view_proj` on a picture `aspect` wide for its height; nullopt for none.
std::optional<radio_control> radio_control_at(const glm::mat4& view_proj, const glm::mat4& cart, const prop_model& model,
                                              const glm::vec2& cursor, float aspect);

// Back or next held down since `seconds` ago; `fragment` is how long the
// search has played since its last jump.
struct radio_hold {
    radio_control control = radio_control::next;
    float seconds = 0.0f;
    float fragment = 0.0f;
};

// One frame of a hold: still held (none once let go or off the button), a
// skip when it was let go before the search began, and how far to move the song.
struct radio_hold_step {
    std::optional<radio_hold> hold;
    bool skip = false;
    float seek_seconds = 0.0f;
};

// `hold` after `dt` more seconds, the button `down` and the cursor still
// `on_button`. Leaving the button drops the hold without a skip.
radio_hold_step step_radio_hold(const radio_hold& hold, const radio_search& search, bool down, bool on_button, float dt);
bool radio_searching(const radio_hold& hold, const radio_search& search);

// What the display says: how far into the song while `searching`, the song
// (after MIX in a mix), STOP, or that the music folder has no songs.
std::string radio_face_line(const radio_state& state, const text_assets& text, bool searching);

// `line` in `font` on a display `columns` dots wide and the font's height
// tall: left-aligned when it fits, else scrolling leftwards round and round
// after `seconds` of being shown.
render_radio_face radio_face(const pixel_font_data& font, const std::string& line, int columns, float seconds);
