#include "audio/radio_stream.h"

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <algorithm>
#include <cstdint>
#include <random>
#include <utility>

namespace {
// On the mixing thread: no SDL3_mixer calls, only the flag.
void SDLCALL song_stopped(void* const ended, MIX_Track*) {
    static_cast<std::atomic<bool>*>(ended)->store(true);
}

// On the feed's worker thread. SDL3_mixer documents loading as thread safe;
// unlike predecoding, this keeps the file's bytes and decodes while playing.
radio_song load_song(MIX_Mixer* const mixer, const std::filesystem::path& path) {
    const std::string name = path.u8string();
    SDL_IOStream* const io = SDL_IOFromFile(name.c_str(), "rb");
    if (io == nullptr) {
        SDL_Log("radio song could not be opened: %s - %s", name.c_str(), SDL_GetError());
        return nullptr;
    }
    MIX_Audio* const audio = MIX_LoadAudio_IO(mixer, io, false, true);
    if (audio == nullptr) {
        SDL_Log("radio song could not be loaded: %s - %s", name.c_str(), SDL_GetError());
        return nullptr;
    }
    return radio_song(audio, [](MIX_Audio* const loaded) { MIX_DestroyAudio(loaded); });
}

std::uint64_t random_seed() {
    std::random_device device;
    return (static_cast<std::uint64_t>(device()) << 32) | device();
}
}

void radio_stream::track_deleter::operator()(MIX_Track* const track) const {
    MIX_DestroyTrack(track);
}

radio_stream::radio_stream() = default;

radio_stream::~radio_stream() {
    shutdown();
}

bool radio_stream::init(MIX_Mixer* const mixer, MIX_Group* const group, warn_function warn) {
    shutdown();
    warn_ = std::move(warn);
    track_.reset(MIX_CreateTrack(mixer));
    if (!track_) {
        warn_("radio_track", std::string("SDL3_mixer radio track failed: ") + SDL_GetError());
        return false;
    }
    if (group != nullptr) {
        MIX_SetTrackGroup(track_.get(), group);
    }
    feed_ = std::make_unique<radio_feed>([mixer](const std::filesystem::path& path) { return load_song(mixer, path); },
                                         random_seed());
    return true;
}

// The worker may be loading: it joins first, then the track and the songs go.
void radio_stream::shutdown() {
    if (track_) {
        MIX_SetTrackStoppedCallback(track_.get(), nullptr, nullptr);
        MIX_StopTrack(track_.get(), 0);
    }
    feed_.reset();
    track_.reset();
}

void radio_stream::configure(const sound_spread& spread, const radio_search& search) {
    spread_ = spread;
    search_ = search;
}

void radio_stream::set_listener(const sound_listener& listener, const float meters_per_world_unit) {
    listener_ = listener;
    meters_per_world_unit_ = meters_per_world_unit;
}

void radio_stream::set_level(const float level) {
    level_ = level;
}

void radio_stream::set_position(const std::optional<glm::vec3>& position) {
    position_ = position;
}

void radio_stream::set_folder(const std::filesystem::path& folder) {
    if (feed_) {
        feed_->set_folder(folder);
    }
}

void radio_stream::play() {
    if (feed_) {
        feed_->play();
    }
}

void radio_stream::stop() {
    if (feed_) {
        feed_->stop();
    }
}

void radio_stream::next() {
    if (feed_) {
        feed_->next();
    }
}

void radio_stream::back() {
    if (feed_) {
        feed_->back();
    }
}

void radio_stream::set_mix(const bool mix) {
    if (feed_) {
        feed_->set_mix(mix);
    }
}

// Stopping with the stopped callback still set ends the song as if it ran out.
void radio_stream::seek_by(const float seconds) {
    if (!feed_ || !track_ || !MIX_TrackPlaying(track_.get())) {
        return;
    }
    MIX_Track* const track = track_.get();
    const Sint64 target = std::max<Sint64>(
        0, MIX_GetTrackPlaybackPosition(track) + MIX_TrackMSToFrames(track, static_cast<Sint64>(seconds * 1000.0f)));
    MIX_Audio* const audio = MIX_GetTrackAudio(track);
    const Sint64 length = audio != nullptr ? MIX_GetAudioDuration(audio) : MIX_DURATION_UNKNOWN;
    if (length >= 0 && target >= length) {
        MIX_StopTrack(track, 0);
    } else if (!MIX_SetTrackPlaybackPosition(track, target)) {
        warn_("radio_seek", std::string("radio song could not be searched: ") + SDL_GetError());
    }
}

radio_state radio_stream::state() const {
    radio_state state;
    if (feed_) {
        state.playing = feed_->playing();
        state.mix = feed_->mix();
        state.no_songs = feed_->no_songs();
        state.song_name = feed_->song_name();
    }
    if (track_ && MIX_TrackPlaying(track_.get())) {
        state.position_seconds =
            static_cast<float>(MIX_TrackFramesToMS(track_.get(), MIX_GetTrackPlaybackPosition(track_.get()))) / 1000.0f;
    }
    return state;
}

// The old song's callback is removed before it stops, so only the song's own
// end raises the flag.
void radio_stream::halt() {
    MIX_SetTrackStoppedCallback(track_.get(), nullptr, nullptr);
    MIX_StopTrack(track_.get(), 0);
    ended_.store(false);
}

void radio_stream::start(const radio_song& song) {
    halt();
    apply_placement();
    if (!MIX_SetTrackAudio(track_.get(), static_cast<MIX_Audio*>(song.get())) ||
        !MIX_SetTrackStoppedCallback(track_.get(), song_stopped, &ended_) || !MIX_PlayTrack(track_.get(), 0)) {
        warn_("radio_start", std::string("radio song could not be played: ") + SDL_GetError());
        feed_->on_air_failed();
    }
}

// Heard from the radio's place by the listener's ears; silent with no radio in the world.
void radio_stream::apply_placement() {
    sound_mix mix;
    mix.gain = 0.0f;
    if (position_ && spread_) {
        mix = place_sound(*spread_, *position_, listener_, meters_per_world_unit_);
    }
    const stereo_gains sides = stereo_for(mix.pan);
    const MIX_StereoGains gains{sides.left, sides.right};
    MIX_SetTrackStereo(track_.get(), &gains);
    MIX_SetTrackGain(track_.get(), mix.gain * level_);
}

void radio_stream::update() {
    if (!feed_ || !track_) {
        return;
    }
    const radio_step step = feed_->update(ended_.exchange(false));
    if (step.stop) {
        halt();
    } else if (step.start) {
        start(step.start);
    }
    apply_placement();
}
