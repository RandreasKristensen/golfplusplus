#pragma once

// The system's media keys, sent when the cart radio's play, next and back
// are pressed so any music player (Spotify included) follows the radio.
// Windows sends them as key presses; macOS and Linux do not send them yet.

enum class media_key {
    play_pause,
    next,
    previous
};

void send_media_key(media_key key);
