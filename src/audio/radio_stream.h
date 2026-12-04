#pragma once

// The cart radio's sound: one SDL3_mixer track in its own group, playing
// the songs audio/radio_feed.h picks, heard from the radio's place in the
// world (silent with no radio in the world). Songs load on the feed's worker
// thread with their compressed bytes kept in memory and decoded while they
// play; the frame only starts a finished load. The mixer's stopped callback
// only raises a flag the frame reads. Clean sound, no filter. Failures are
// logged once and the game runs on.

#include "audio/audio_manifest.h"
#include "audio/radio_feed.h"
#include "audio/sound_placement.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include <glm/vec3.hpp>

struct MIX_Group;
struct MIX_Mixer;
struct MIX_Track;

// What the radio's face shows.
struct radio_state {
    bool playing = false;
    bool mix = false;
    bool no_songs = false;  // the folder is empty (or nothing in it plays)
    std::string song_name;  // the current song's file name without extension
    float position_seconds = 0.0f;  // how far into the song on the air
};

class radio_stream {
public:
    using warn_function = std::function<void(const std::string& key, const std::string& message)>;

    radio_stream();
    radio_stream(const radio_stream&) = delete;
    radio_stream& operator=(const radio_stream&) = delete;
    ~radio_stream();

    // Makes the radio's track in `group`; false without sound (every call
    // after is then a no-op).
    bool init(MIX_Mixer* mixer, MIX_Group* group, warn_function warn);
    // Joins the worker and frees the track; before the mixer goes.
    void shutdown();

    // How far the radio carries and how it searches (the manifest's), the
    // listener's ears, and the player's radio level (0..1).
    void configure(const sound_spread& spread, const radio_search& search);
    // None until configured.
    const std::optional<radio_search>& search() const { return search_; }
    void set_listener(const sound_listener& listener, float meters_per_world_unit);
    void set_level(float level);

    // Where the radio is in the world, or none.
    void set_position(const std::optional<glm::vec3>& position);
    // Lists this folder and starts again with what is in it.
    void set_folder(const std::filesystem::path& folder);
    void play();
    void stop();
    void next();
    void back();
    void set_mix(bool mix);
    // Moves the song on the air by `seconds`, never before its start; past
    // its end it ends, and the next song comes on.
    void seek_by(float seconds);
    radio_state state() const;

    // Once a frame: starts a loaded song, ends a stopped one, and sets the
    // track's level and pan.
    void update();

private:
    struct track_deleter {
        void operator()(MIX_Track* track) const;
    };

    void start(const radio_song& song);
    void halt();
    void apply_placement();

    std::unique_ptr<radio_feed> feed_;
    std::unique_ptr<MIX_Track, track_deleter> track_;
    warn_function warn_;
    std::atomic<bool> ended_{false};  // set by the mixer's stopped callback
    std::optional<sound_spread> spread_;
    std::optional<radio_search> search_;
    sound_listener listener_;
    float meters_per_world_unit_ = 1.0f;
    float level_ = 1.0f;
    std::optional<glm::vec3> position_;
};
