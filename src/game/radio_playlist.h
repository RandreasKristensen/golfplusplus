#pragma once

// The cart radio's songs: the player's music folder listed in natural order,
// and which song plays now and next, in order or as a mix (a shuffle that
// plays every song once before any repeats). Pure and SDL-free; the audio
// side (audio/radio_feed.h) loads and plays what this picks.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// <save_root>/music, beside settings_file_path's settings.json.
std::filesystem::path music_folder_path(const std::filesystem::path& save_root);

// The playable files (.mp3 .ogg .wav, any case) in `folder` and its
// subfolders, in natural order of their paths below it. A missing or
// unreadable folder, or an entry that errors, gives fewer files, never an error.
std::vector<std::filesystem::path> list_music_files(const std::filesystem::path& folder);

// Case-insensitive order where a run of digits counts by value: "2" before "10".
bool natural_less(const std::string& a, const std::string& b);

// A song's name on the radio's face: its file name without the extension.
std::string song_display_name(const std::filesystem::path& song);

class radio_playlist {
public:
    // `seed` makes every shuffle repeatable.
    explicit radio_playlist(std::uint64_t seed);

    // The songs in natural order; starts again at the first song of the
    // order (a shuffled one in a mix) and forgets which songs failed.
    void set_songs(std::vector<std::filesystem::path> songs);
    // In order or a mix. The current song keeps playing: a mix starts with it,
    // in order carries on after it.
    void set_mix(bool mix);
    bool mix() const { return mix_; }

    std::size_t song_count() const { return songs_.size(); }
    const std::filesystem::path& song(std::size_t index) const { return songs_[index]; }
    // Whether any song has not failed.
    bool available() const;
    // The index in the song list of the song now playing or about to.
    std::optional<std::size_t> current() const;
    // The song after the current one, which next() would make current: it
    // is known ahead, across the end of a pass, so it can be loaded early.
    std::optional<std::size_t> upcoming();

    // To the following song; after the last, to a new pass (a new shuffle in a
    // mix, never starting with the song just played when there are two or more).
    void next();
    // To the previous song of this pass; at the pass's first song it stays
    // (the song restarts), never wrapping.
    void back();
    // A song that could not be opened is skipped from now on; next() and
    // upcoming() never return it, and available() is false once all failed.
    void mark_failed(std::size_t index);

private:
    struct step {
        std::size_t position = 0;
        bool new_pass = false;
    };
    std::vector<std::size_t> natural_order() const;
    std::vector<std::size_t> shuffled_order(std::optional<std::size_t> avoid_first);
    std::vector<std::size_t> pass(std::optional<std::size_t> avoid_first);
    const std::vector<std::size_t>& following_pass();
    std::optional<step> find_next();
    std::uint64_t random();

    std::vector<std::filesystem::path> songs_;
    std::vector<bool> failed_;
    std::vector<std::size_t> order_;  // this pass: song indices
    std::vector<std::size_t> next_pass_;  // built when first needed, empty until then
    std::size_t position_ = 0;
    bool mix_ = false;
    std::uint64_t state_;
};
