#pragma once

// The cart radio's brain, without any sound device: which song is on the
// air, which is loaded ahead, and the one worker thread that lists the
// music folder and loads songs so the frame never waits on the disk. The
// loader is injected (audio/radio_stream.h loads with SDL3_mixer); the frame
// loop calls update() once a frame, which only picks up what the worker
// has finished and says what the track should do. Songs load ahead, so one
// follows another at once. A song the loader fails on is skipped.

#include "game/radio_playlist.h"

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

// A loaded song, whatever the loader makes of it; null means it failed.
using radio_song = std::shared_ptr<void>;
// Runs on the worker thread.
using radio_loader = std::function<radio_song(const std::filesystem::path&)>;

// What the track should do now: play `start` (replacing whatever plays), or
// stop. Neither when nothing changes.
struct radio_step {
    radio_song start;
    bool stop = false;
};

class radio_feed {
public:
    radio_feed(radio_loader loader, std::uint64_t seed);
    radio_feed(const radio_feed&) = delete;
    radio_feed& operator=(const radio_feed&) = delete;
    ~radio_feed();

    // Lists the folder on the worker and starts again with what is in it.
    void set_folder(const std::filesystem::path& folder);
    void play();
    void stop();
    void next();
    void back();
    void set_mix(bool mix);
    // The song on the air could not be played: skip it from now on.
    void on_air_failed();

    // Once a frame; never blocks. `song_ended` is whether the song on the
    // track finished by itself since the last call.
    radio_step update(bool song_ended);

    bool playing() const { return playing_; }
    bool mix() const { return playlist_.mix(); }
    // The folder was listed and has nothing playable in it.
    bool no_songs() const { return listed_ && !playlist_.available(); }
    // The current song's name, empty when there is none.
    std::string song_name() const;

private:
    struct load_job {
        std::uint64_t ticket = 0;
        std::filesystem::path path;
    };
    struct listing {
        std::uint64_t generation = 0;
        std::vector<std::filesystem::path> songs;
    };
    struct load_result {
        std::uint64_t ticket = 0;
        radio_song song;
    };
    struct ready_song {
        std::size_t index = 0;
        radio_song song;
    };

    void work();
    void collect();
    void request(std::size_t index);

    radio_loader loader_;
    radio_playlist playlist_;
    bool playing_ = false;
    bool listed_ = false;
    bool dismissed_ = false;  // the song on the air is no longer the wanted one (next, back)
    std::optional<std::size_t> on_air_;
    radio_song on_air_song_;  // kept alive while it plays
    std::optional<ready_song> ready_;
    std::optional<std::size_t> requested_;  // index the worker has been asked for
    std::uint64_t listing_generation_ = 0;
    std::uint64_t next_ticket_ = 0;
    std::uint64_t requested_ticket_ = 0;

    std::mutex mutex_;
    std::condition_variable wake_;
    bool quit_ = false;
    std::optional<std::pair<std::uint64_t, std::filesystem::path>> list_job_;
    std::optional<load_job> load_job_;
    std::optional<listing> listed_result_;
    std::optional<load_result> loaded_result_;
    std::thread worker_;
};
