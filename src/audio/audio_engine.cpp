#include "audio/audio_engine.h"

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <algorithm>
#include <system_error>

namespace {
constexpr int mixer_frequency = 44100;
constexpr int mixer_outputs = 2;  // stereo
constexpr int loop_forever = -1;
// SDL3_mixer's range for a track's frequency ratio.
constexpr float min_frequency_ratio = 0.01f;
constexpr float max_frequency_ratio = 100.0f;

// The mixer's post-mix callback, on the mixing thread with the mixer locked:
// the whole mix, ambience included, through the underwater filter.
void SDLCALL filter_mix(void* const filter_data, MIX_Mixer*, const SDL_AudioSpec* const spec, float* const pcm,
                        const int samples) {
    if (spec->channels > 0) {
        static_cast<underwater_filter*>(filter_data)->process(pcm, samples / spec->channels, spec->channels, spec->freq);
    }
}

// Starts `track` on its audio, looping forever or once.
bool play_track(MIX_Track* const track, const bool loop) {
    const SDL_PropertiesID options = SDL_CreateProperties();
    if (loop) {
        SDL_SetNumberProperty(options, MIX_PROP_PLAY_LOOPS_NUMBER, loop_forever);
    }
    const bool started = MIX_PlayTrack(track, options);
    SDL_DestroyProperties(options);
    return started;
}
}

void audio_engine::mix_deleter::operator()(MIX_Mixer* mixer) const {
    MIX_DestroyMixer(mixer);
}

void audio_engine::mix_deleter::operator()(MIX_Group* group) const {
    MIX_DestroyGroup(group);
}

void audio_engine::mix_deleter::operator()(MIX_Track* track) const {
    MIX_DestroyTrack(track);
}

void audio_engine::mix_deleter::operator()(MIX_Audio* audio) const {
    MIX_DestroyAudio(audio);
}

audio_engine::~audio_engine() {
    shutdown();
}

bool audio_engine::init() {
    if (initialized_) {
        return mixer_ != nullptr;
    }

    initialized_ = true;
    if (SDL_WasInit(SDL_INIT_AUDIO) == 0 && !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        warn_once("sdl_audio_init", std::string("SDL audio init failed: ") + SDL_GetError());
        return false;
    }

    if (!MIX_Init()) {
        warn_once("mix_init", std::string("SDL3_mixer init failed: ") + SDL_GetError());
        return false;
    }
    mix_initialized_ = true;

    const SDL_AudioSpec wanted{SDL_AUDIO_F32, mixer_outputs, mixer_frequency};
    mixer_.reset(MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &wanted));
    if (!mixer_) {
        warn_once("mix_open_audio", std::string("SDL3_mixer open audio failed: ") + SDL_GetError());
        return false;
    }

    // Configured under the mixer lock once the manifest is loaded; until
    // then the filter passes everything through.
    MIX_SetPostMixCallback(mixer_.get(), filter_mix, &filter_);

    world_group_.reset(MIX_CreateGroup(mixer_.get()));
    ambience_group_.reset(MIX_CreateGroup(mixer_.get()));
    radio_group_.reset(MIX_CreateGroup(mixer_.get()));
    ambience_track_.reset(MIX_CreateTrack(mixer_.get()));
    if (!ambience_track_) {
        warn_once("mix_ambience_track", std::string("SDL3_mixer ambience track failed: ") + SDL_GetError());
    } else if (ambience_group_) {
        MIX_SetTrackGroup(ambience_track_.get(), ambience_group_.get());
    }
    radio_.init(mixer_.get(), radio_group_.get(),
                [this](const std::string& key, const std::string& message) { warn_once(key, message); });
    return true;
}

bool audio_engine::load_manifest(const std::filesystem::path& manifest_path) {
    unload_manifest();

    const audio_manifest_parse_result result = load_audio_manifest_from_file(manifest_path.string());
    if (!result.manifest) {
        warn_once("manifest:" + manifest_path.string(), result.error);
        return false;
    }

    radio_.configure(result.manifest->radio, result.manifest->search);
    if (mixer_) {
        for (int channel = 0; channel < result.manifest->voices.channels; ++channel) {
            voice_track voice;
            voice.track.reset(MIX_CreateTrack(mixer_.get()));
            if (!voice.track) {
                warn_once("mix_voice_track", std::string("SDL3_mixer track failed: ") + SDL_GetError());
                continue;
            }
            if (world_group_) {
                MIX_SetTrackGroup(voice.track.get(), world_group_.get());
            }
            voice_tracks_.push_back(std::move(voice));
        }
        voices_.reset(static_cast<int>(voice_tracks_.size()), result.manifest->voices.loops);

        MIX_LockMixer(mixer_.get());
        filter_.configure(result.manifest->underwater);
        MIX_UnlockMixer(mixer_.get());
    }

    const std::filesystem::path audio_root = manifest_path.parent_path();
    for (const audio_sound_definition& sound : result.manifest->sounds) {
        const std::filesystem::path path = audio_root / sound.file;
        std::error_code error;
        if (!std::filesystem::exists(path, error)) {
            warn_once("missing:" + path.string(), "audio asset missing: " + path.string());
            continue;
        }
        if (!mixer_) {
            continue;
        }

        // Effects are decoded once here; the ambience streams from its file.
        const bool ambience = sound.type == audio_sound_type::ambience;
        std::unique_ptr<MIX_Audio, mix_deleter> audio(MIX_LoadAudio(mixer_.get(), path.string().c_str(), !ambience));
        if (!audio) {
            warn_once("load:" + path.string(), "audio load failed: " + path.string() + " - " + SDL_GetError());
            continue;
        }
        if (!ambience && MIX_GetAudioDuration(audio.get()) <= 0) {
            warn_once("load:" + path.string(), "audio load failed: " + path.string() + " has no sound in it");
            continue;
        }
        const float mix_gain = sound_mix_gain(*result.manifest, sound);
        auto& sounds = ambience ? ambiences_ : effects_;
        sounds[sound.id] = loaded_sound{std::move(audio), mix_gain, sound.type, sound.spread};
    }
    return true;
}

void audio_engine::set_listener(const sound_listener& listener, const float meters_per_world_unit) {
    listener_ = listener;
    meters_per_world_unit_ = meters_per_world_unit;
    radio_.set_listener(listener, meters_per_world_unit);
}

sound_mix audio_engine::heard(const loaded_sound& sound, const std::optional<glm::vec3>& position) const {
    return position && sound.spread ? place_sound(*sound.spread, *position, listener_, meters_per_world_unit_) : sound_mix{};
}

float audio_engine::track_gain(const loaded_sound& sound, const float placed_gain) const {
    return placed_gain * played_gain(sound.mix_gain, sound.type, levels_);
}

bool audio_engine::track_channels::playing(const int channel) const {
    return MIX_TrackPlaying(engine_.voice_tracks_[static_cast<std::size_t>(channel)].track.get());
}

// Mixed before it starts, so its first samples play at their level. A track
// is reused, so what a loop changed on it (its rate) is set anew each start.
bool audio_engine::track_channels::start(const int channel, const std::string& sound, const sound_mix& mix,
                                         pitched_loop* const loop) {
    const auto it = engine_.effects_.find(sound);
    if (it == engine_.effects_.end()) {
        return false;
    }
    voice_track& voice = engine_.voice_tracks_[static_cast<std::size_t>(channel)];
    if (!MIX_SetTrackAudio(voice.track.get(), it->second.audio.get())) {
        return false;
    }
    voice.sound = &it->second;
    voice.loop = loop;
    this->mix(channel, mix);
    if (!play_track(voice.track.get(), loop != nullptr)) {
        voice.sound = nullptr;
        voice.loop = nullptr;
        return false;
    }
    return true;
}

// The sound's pan as SDL3_mixer's stereo gains, its level as the track's
// gain, and a loop's pitch as the track's frequency ratio.
void audio_engine::track_channels::mix(const int channel, const sound_mix& mix) {
    voice_track& voice = engine_.voice_tracks_[static_cast<std::size_t>(channel)];
    if (voice.sound == nullptr) {
        return;
    }
    const stereo_gains sides = stereo_for(mix.pan);
    const MIX_StereoGains gains{sides.left, sides.right};
    voice.placed_gain = mix.gain;
    MIX_SetTrackStereo(voice.track.get(), &gains);
    MIX_SetTrackGain(voice.track.get(), engine_.track_gain(*voice.sound, mix.gain));
    const float ratio = voice.loop != nullptr ? voice.loop->ratio : 1.0f;
    MIX_SetTrackFrequencyRatio(voice.track.get(), std::clamp(ratio, min_frequency_ratio, max_frequency_ratio));
}

void audio_engine::track_channels::halt(const int channel) {
    voice_track& voice = engine_.voice_tracks_[static_cast<std::size_t>(channel)];
    MIX_StopTrack(voice.track.get(), 0);
    voice.sound = nullptr;
    voice.loop = nullptr;
}

void audio_engine::play(const std::string& id) {
    if (!mixer_) {
        return;
    }
    const auto it = effects_.find(id);
    if (it == effects_.end()) {
        warn_once("play:" + id, "audio sound unavailable: " + id);
        return;
    }
    voices_.play(id, sound_mix{});
}

// Out of earshot it is not played at all.
void audio_engine::play_at(const std::string& id, const glm::vec3& position) {
    if (!mixer_) {
        return;
    }
    const auto it = effects_.find(id);
    if (it == effects_.end()) {
        warn_once("play:" + id, "audio sound unavailable: " + id);
        return;
    }
    voices_.play(id, heard(it->second, position));
}

void audio_engine::set_loops(const std::vector<loop_request>& loops) {
    if (!mixer_) {
        return;
    }
    std::vector<loop_sound> sounds;
    for (const loop_request& loop : loops) {
        const auto it = effects_.find(loop.sound);
        if (it == effects_.end()) {
            warn_once("loop:" + loop.sound, "audio loop unavailable: " + loop.sound);
            continue;
        }
        sounds.push_back(loop_sound{loop.key, loop.sound, heard(it->second, loop.position), loop.pitch});
    }
    voices_.set_loops(sounds);
}

void audio_engine::start_ambience(const std::string& id) {
    if (!mixer_ || !ambience_track_ || active_ambience_ == id) {
        return;
    }
    MIX_StopTrack(ambience_track_.get(), 0);
    active_ambience_.clear();

    const auto it = ambiences_.find(id);
    if (it == ambiences_.end()) {
        warn_once("ambience:" + id, "audio ambience unavailable: " + id);
        return;
    }
    MIX_SetTrackGain(ambience_track_.get(), track_gain(it->second, 1.0f));
    if (MIX_SetTrackAudio(ambience_track_.get(), it->second.audio.get()) && play_track(ambience_track_.get(), true)) {
        active_ambience_ = id;
    }
}

// Each track's gain follows the levels at once, loops included.
void audio_engine::set_levels(const audio_levels& levels) {
    levels_ = levels;
    radio_.set_level(played_radio_gain(levels));
    if (!mixer_) {
        return;
    }
    for (const voice_track& voice : voice_tracks_) {
        if (voice.sound != nullptr) {
            MIX_SetTrackGain(voice.track.get(), track_gain(*voice.sound, voice.placed_gain));
        }
    }
    const auto it = ambiences_.find(active_ambience_);
    if (it != ambiences_.end()) {
        MIX_SetTrackGain(ambience_track_.get(), track_gain(it->second, 1.0f));
    }
}

void audio_engine::set_underwater(const bool underwater) {
    filter_.set_target(underwater);
}

void audio_engine::shutdown() {
    radio_.shutdown();
    unload_manifest();
    ambience_track_.reset();
    radio_group_.reset();
    ambience_group_.reset();
    world_group_.reset();
    if (mixer_) {
        MIX_SetPostMixCallback(mixer_.get(), nullptr, nullptr);
        mixer_.reset();
    }
    if (mix_initialized_) {
        MIX_Quit();
        mix_initialized_ = false;
    }
    if (initialized_) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        initialized_ = false;
    }
}

// Every track stops before the sounds they play are freed.
void audio_engine::unload_manifest() {
    if (mixer_) {
        voices_.reset(0, 0);
        if (ambience_track_) {
            MIX_StopTrack(ambience_track_.get(), 0);
        }
    }
    voice_tracks_.clear();
    active_ambience_.clear();
    effects_.clear();
    ambiences_.clear();
}

void audio_engine::warn_once(const std::string& key, const std::string& message) {
    if (warned_.insert(key).second) {
        SDL_Log("%s", message.c_str());
    }
}
