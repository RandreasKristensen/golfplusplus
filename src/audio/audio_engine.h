#pragma once

// Plays the sounds in assets/sound/sounds.json through SDL3_mixer: one mixer
// on the default playback device, sounds as MIX_Audio, those in the world
// from where they happen (audio/sound_placement.h) on tracks shared out by
// audio/voice_pool.h. Tracks sit in groups by what they are (the world's
// effects and loops, the ambience, the radio), so a later bus can be faded or filtered
// alone; the underwater filter runs on the whole mix. Missing files and
// failed loads are logged once and then ignored, so the game runs without
// audio.

#include "audio/audio_manifest.h"
#include "audio/radio_stream.h"
#include "audio/sound_placement.h"
#include "audio/underwater_filter.h"
#include "audio/voice_pool.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <glm/vec3.hpp>

struct MIX_Audio;
struct MIX_Group;
struct MIX_Mixer;
struct MIX_Track;

// A looping sound heard from `position` in the world, at `pitch` times its rate.
struct loop_request {
    std::string key;
    std::string sound;
    glm::vec3 position{0.0f};
    float pitch = 1.0f;
};

class audio_engine {
public:
    audio_engine() = default;
    audio_engine(const audio_engine&) = delete;
    audio_engine& operator=(const audio_engine&) = delete;
    ~audio_engine();

    bool init();
    bool load_manifest(const std::filesystem::path& manifest_path);
    // Where placed sounds are heard from from now on: the frame's camera.
    void set_listener(const sound_listener& listener, float meters_per_world_unit);
    // Plays a sound at full level, centred.
    void play(const std::string& id);
    // Plays a sound from `position` in the world, if its manifest entry is
    // placed (else as play).
    void play_at(const std::string& id, const glm::vec3& position);
    // The loops heard from now, by key (several may play one sound): each
    // starts or keeps playing from its position at its pitch; any other
    // stops. Out of earshot or past the loops' share a loop is silent.
    void set_loops(const std::vector<loop_request>& loops);
    // Switches the background ambience (no-op if it is already playing).
    void start_ambience(const std::string& id);
    // The player's volume levels, applied live: to every loaded sound,
    // including those playing and looping now, and to the ambience.
    void set_levels(const audio_levels& levels);
    // Whether the listener is under water: everything heard is muffled,
    // glided in and out (audio/underwater_filter.h).
    void set_underwater(bool underwater);
    // The cart radio: its songs, controls and place in the world
    // (audio/radio_stream.h); its level follows set_levels and its distances
    // the manifest.
    radio_stream& radio() { return radio_; }
    void shutdown();

private:
    struct mix_deleter {
        void operator()(MIX_Mixer* mixer) const;
        void operator()(MIX_Group* group) const;
        void operator()(MIX_Track* track) const;
        void operator()(MIX_Audio* audio) const;
    };
    struct loaded_sound {
        std::unique_ptr<MIX_Audio, mix_deleter> audio;
        float mix_gain = 0.0f;  // sound_mix_gain
        audio_sound_type type = audio_sound_type::sfx;
        std::optional<sound_spread> spread;
    };
    // One of the voice pool's channels: a track, and what it plays now.
    struct voice_track {
        std::unique_ptr<MIX_Track, mix_deleter> track;
        const loaded_sound* sound = nullptr;
        float placed_gain = 1.0f;  // sound_mix::gain of what it plays
        const pitched_loop* loop = nullptr;
    };

    // The mixer's tracks as voices_ drives them.
    class track_channels final : public mixer_channels {
    public:
        explicit track_channels(audio_engine& engine) : engine_(engine) {}
        bool playing(int channel) const override;
        bool start(int channel, const std::string& sound, const sound_mix& mix, pitched_loop* loop) override;
        void mix(int channel, const sound_mix& mix) override;
        void halt(int channel) override;

    private:
        audio_engine& engine_;
    };

    // `sound` heard from `position`, or full and centred with none.
    sound_mix heard(const loaded_sound& sound, const std::optional<glm::vec3>& position) const;
    // The level a track plays `sound` at: where it is placed, and the player's levels.
    float track_gain(const loaded_sound& sound, float placed_gain) const;
    void unload_manifest();
    void warn_once(const std::string& key, const std::string& message);

    bool initialized_ = false;
    bool mix_initialized_ = false;  // MIX_Init succeeded, so shutdown pairs it with MIX_Quit
    underwater_filter filter_;  // run on the mixing thread, configured with the mixer locked
    std::unique_ptr<MIX_Mixer, mix_deleter> mixer_;
    std::unique_ptr<MIX_Group, mix_deleter> world_group_;
    std::unique_ptr<MIX_Group, mix_deleter> ambience_group_;
    std::unique_ptr<MIX_Group, mix_deleter> radio_group_;
    radio_stream radio_;
    std::unique_ptr<MIX_Track, mix_deleter> ambience_track_;
    std::vector<voice_track> voice_tracks_;
    std::unordered_map<std::string, loaded_sound> effects_;
    std::unordered_map<std::string, loaded_sound> ambiences_;
    track_channels channels_{*this};
    voice_pool voices_{channels_};
    std::unordered_set<std::string> warned_;
    std::string active_ambience_;
    audio_levels levels_;
    sound_listener listener_;
    float meters_per_world_unit_ = 1.0f;
};
