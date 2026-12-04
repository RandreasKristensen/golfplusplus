#include "core/media_keys.h"

#include <SDL3/SDL.h>

#ifdef _WIN32
#include <windows.h>
#endif

#ifdef _WIN32
void send_media_key(const media_key key) {
    const WORD code = key == media_key::play_pause ? VK_MEDIA_PLAY_PAUSE
        : key == media_key::next                   ? VK_MEDIA_NEXT_TRACK
                                                   : VK_MEDIA_PREV_TRACK;
    INPUT presses[2] = {};
    presses[0].type = INPUT_KEYBOARD;
    presses[0].ki.wVk = code;
    presses[1] = presses[0];
    presses[1].ki.dwFlags = KEYEVENTF_KEYUP;
    if (SendInput(2, presses, sizeof(INPUT)) != 2) {
        SDL_Log("Media key not sent: %lu", static_cast<unsigned long>(GetLastError()));
    }
}
#else
void send_media_key(media_key) {}
#endif
