#include "doctest.h"

#include "audio/audio_manifest.h"
#include "audio/radio_feed.h"
#include "game/radio_playlist.h"

#include "test_support.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace {
// A temporary folder of files, removed when it goes out of scope.
class music_folder {
public:
    music_folder() {
        static int counter = 0;
        root_ = std::filesystem::temp_directory_path() / ("golfpp_test_radio_" + std::to_string(++counter));
        std::error_code error;
        std::filesystem::remove_all(root_, error);
        std::filesystem::create_directories(root_, error);
    }
    music_folder(const music_folder&) = delete;
    music_folder& operator=(const music_folder&) = delete;
    ~music_folder() {
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }
    const std::filesystem::path& path() const { return root_; }
    void add(const std::string& relative) const {
        std::error_code error;
        std::filesystem::create_directories((root_ / relative).parent_path(), error);
        std::ofstream(root_ / relative, std::ios::binary) << "x";
    }

private:
    std::filesystem::path root_;
};

std::vector<std::filesystem::path> numbered_songs(const int count) {
    std::vector<std::filesystem::path> songs;
    for (int i = 0; i < count; ++i) {
        songs.emplace_back("song" + std::to_string(i) + ".mp3");
    }
    return songs;
}

// The songs the playlist plays over `count` next() calls, starting with the current one.
std::vector<std::size_t> played(radio_playlist& playlist, const std::size_t count) {
    std::vector<std::size_t> order;
    for (std::size_t i = 0; i < count; ++i) {
        order.push_back(*playlist.current());
        playlist.next();
    }
    return order;
}

std::vector<std::string> names(const std::vector<std::filesystem::path>& files, const std::filesystem::path& root) {
    std::vector<std::string> result;
    for (const std::filesystem::path& file : files) {
        result.push_back(file.lexically_relative(root).generic_string());
    }
    return result;
}

// Waits up to a few seconds for update() to give a song.
radio_step update_until_started(radio_feed& feed) {
    for (int i = 0; i < 500; ++i) {
        radio_step step = feed.update(false);
        if (step.start || step.stop) {
            return step;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return {};
}

bool wait_for_songs(radio_feed& feed) {
    for (int i = 0; i < 500; ++i) {
        feed.update(false);
        if (!feed.song_name().empty() || feed.no_songs()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}
}

TEST_CASE("the music folder is music beside the settings file") {
    const std::filesystem::path root = "saves";
    CHECK(music_folder_path(root).parent_path() == settings_file_path(root).parent_path());
    CHECK(music_folder_path(root).filename() == "music");
}

TEST_CASE("natural order puts 2 before 10 and ignores case") {
    CHECK(natural_less("2", "10"));
    CHECK(!natural_less("10", "2"));
    CHECK(natural_less("track 2.mp3", "Track 10.mp3"));
    CHECK(natural_less("a9b", "A10b"));
    CHECK(natural_less("Apple", "banana"));
    CHECK(natural_less("1", "01") != natural_less("01", "1"));  // equal by value, still a strict order
    CHECK(!natural_less("a", "a"));
    CHECK(natural_less("a", "ab"));
}

TEST_CASE("the folder is listed with subfolders, in natural order, only playable files") {
    const music_folder folder;
    folder.add("10 ten.mp3");
    folder.add("2 two.OGG");
    folder.add("notes.txt");
    folder.add("cover.png");
    folder.add("Album/1 one.wav");
    folder.add("Album/Deep/3 three.mp3");
    folder.add("Album/readme.md");
    const std::vector<std::string> listed = names(list_music_files(folder.path()), folder.path());
    const std::vector<std::string> expected{"2 two.OGG", "10 ten.mp3", "Album/1 one.wav", "Album/Deep/3 three.mp3"};
    CHECK(listed == expected);
}

TEST_CASE("a missing or empty music folder has no songs and no error") {
    const music_folder folder;
    CHECK(list_music_files(folder.path()).empty());
    CHECK(list_music_files(folder.path() / "nowhere").empty());
    folder.add("empty/notes.txt");
    CHECK(list_music_files(folder.path()).empty());
}

TEST_CASE("a song's name is its file name without extension") {
    CHECK(song_display_name("music/Album/My Song.mp3") == "My Song");
}

TEST_CASE("in order, songs follow one another and the order starts again after the last") {
    radio_playlist playlist(1);
    playlist.set_songs(numbered_songs(3));
    const std::vector<std::size_t> expected{0, 1, 2, 0, 1, 2, 0};
    CHECK(played(playlist, 7) == expected);
    CHECK(*playlist.upcoming() == 2);
}

TEST_CASE("back goes to the previous song and stays on the first") {
    radio_playlist playlist(1);
    playlist.set_songs(numbered_songs(3));
    playlist.back();
    CHECK(*playlist.current() == 0);
    playlist.next();
    playlist.next();
    playlist.back();
    CHECK(*playlist.current() == 1);
    playlist.back();
    playlist.back();
    CHECK(*playlist.current() == 0);
}

TEST_CASE("a mix plays every song once before any repeats and never opens a pass with the song just played") {
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        radio_playlist playlist(seed);
        playlist.set_songs(numbered_songs(5));
        playlist.set_mix(true);
        const std::vector<std::size_t> order = played(playlist, 5 * 6);
        for (std::size_t pass = 0; pass < 6; ++pass) {
            const std::set<std::size_t> once(order.begin() + static_cast<std::ptrdiff_t>(pass * 5),
                                             order.begin() + static_cast<std::ptrdiff_t>(pass * 5 + 5));
            CHECK(once.size() == 5U);
            if (pass > 0) {
                CHECK(order[pass * 5] != order[pass * 5 - 1]);
            }
        }
    }
}

TEST_CASE("a mix is the same for the same seed, and a single song repeats") {
    radio_playlist a(7);
    radio_playlist b(7);
    a.set_songs(numbered_songs(8));
    b.set_songs(numbered_songs(8));
    a.set_mix(true);
    b.set_mix(true);
    CHECK(played(a, 24) == played(b, 24));

    radio_playlist one(3);
    one.set_songs(numbered_songs(1));
    one.set_mix(true);
    const std::vector<std::size_t> repeated{0, 0, 0};
    CHECK(played(one, 3) == repeated);
}

TEST_CASE("the upcoming song is the one next arrives at, across the end of a pass") {
    radio_playlist playlist(5);
    playlist.set_songs(numbered_songs(4));
    playlist.set_mix(true);
    for (int i = 0; i < 12; ++i) {
        const std::size_t after = *playlist.upcoming();
        playlist.next();
        CHECK(*playlist.current() == after);
    }
}

TEST_CASE("switching between mix and in order keeps the current song") {
    radio_playlist playlist(9);
    playlist.set_songs(numbered_songs(6));
    playlist.next();
    playlist.next();
    CHECK(*playlist.current() == 2);
    playlist.set_mix(true);
    CHECK(*playlist.current() == 2);
    const std::vector<std::size_t> order = played(playlist, 6);
    CHECK(order.front() == 2);
    CHECK(std::set<std::size_t>(order.begin(), order.end()).size() == 6U);
    playlist.set_mix(false);
    const std::size_t now = *playlist.current();
    CHECK(*playlist.upcoming() == (now + 1) % 6);
}

TEST_CASE("a failed song is skipped, and when every song fails the playlist says so") {
    radio_playlist playlist(2);
    playlist.set_songs(numbered_songs(3));
    playlist.mark_failed(1);
    const std::vector<std::size_t> skipping{0, 2, 0, 2};
    CHECK(played(playlist, 4) == skipping);
    playlist.mark_failed(0);
    playlist.mark_failed(2);
    CHECK(!playlist.available());
    CHECK(!playlist.upcoming().has_value());
    const std::size_t before = *playlist.current();
    playlist.next();
    CHECK(*playlist.current() == before);
}

TEST_CASE("an empty playlist has no current song") {
    radio_playlist playlist(2);
    CHECK(!playlist.current().has_value());
    CHECK(!playlist.available());
    playlist.next();
    playlist.back();
    CHECK(!playlist.current().has_value());
}

TEST_CASE("the radio feed lists the folder, loads the song and the one after it, and plays them in turn") {
    const music_folder folder;
    folder.add("1 a.mp3");
    folder.add("2 b.mp3");
    std::atomic<int> loads{0};
    radio_feed feed(
        [&loads](const std::filesystem::path&) {
            ++loads;
            return std::make_shared<int>(1);
        },
        1);
    feed.set_folder(folder.path());
    feed.play();
    REQUIRE(wait_for_songs(feed));
    CHECK(feed.song_name() == "1 a");
    const radio_step first = update_until_started(feed);
    REQUIRE(first.start);
    for (int i = 0; i < 200 && loads < 2; ++i) {
        feed.update(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(loads == 2);
    // The song ends by itself: the next, already loaded, starts in that same update.
    const radio_step second = feed.update(true);
    CHECK(second.start);
    CHECK(feed.song_name() == "2 b");
    feed.stop();
    CHECK(feed.update(false).stop);
}

TEST_CASE("a slow loader never stalls the frame's update") {
    const music_folder folder;
    folder.add("a.mp3");
    folder.add("b.mp3");
    std::atomic<bool> finish{false};
    radio_feed feed(
        [&finish](const std::filesystem::path&) {
            for (int i = 0; i < 400 && !finish; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return std::make_shared<int>(1);
        },
        1);
    feed.set_folder(folder.path());
    feed.play();
    REQUIRE(wait_for_songs(feed));

    std::chrono::steady_clock::duration slowest{};
    for (int frame = 0; frame < 30; ++frame) {
        const auto began = std::chrono::steady_clock::now();
        const radio_step step = feed.update(false);
        slowest = std::max(slowest, std::chrono::steady_clock::now() - began);
        CHECK(!step.start);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(slowest < std::chrono::milliseconds(50));  // the loader takes 2000 ms

    finish = true;
    CHECK(update_until_started(feed).start);
}

TEST_CASE("songs that fail to open are skipped, and a folder where all fail ends without looping") {
    const music_folder folder;
    folder.add("a.mp3");
    folder.add("b.mp3");
    folder.add("c.mp3");
    std::atomic<int> loads{0};
    radio_feed feed(
        [&loads](const std::filesystem::path& path) -> radio_song {
            ++loads;
            return path.stem() == "b" ? std::make_shared<int>(1) : nullptr;
        },
        1);
    feed.set_folder(folder.path());
    feed.play();
    REQUIRE(wait_for_songs(feed));
    REQUIRE(update_until_started(feed).start);
    CHECK(feed.song_name() == "b");
    CHECK(!feed.no_songs());

    radio_feed failing([&loads](const std::filesystem::path&) -> radio_song { return nullptr; }, 1);
    failing.set_folder(folder.path());
    failing.play();
    loads = 0;
    for (int i = 0; i < 300 && !failing.no_songs(); ++i) {
        failing.update(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(failing.no_songs());
    CHECK(loads <= 3);
    CHECK(!failing.update(false).start);
}

TEST_CASE("an empty music folder says there are no songs") {
    const music_folder folder;
    radio_feed feed([](const std::filesystem::path&) -> radio_song { return nullptr; }, 1);
    feed.set_folder(folder.path());
    feed.play();
    REQUIRE(wait_for_songs(feed));
    CHECK(feed.no_songs());
    CHECK(feed.song_name().empty());
}

TEST_CASE("the radio's volume setting and distances come from data") {
    const audio_manifest_parse_result shipped = load_audio_manifest_from_file(asset_root() + "/" + sounds_path);
    REQUIRE(shipped.manifest.has_value());
    CHECK(shipped.manifest->radio.reference > 0.0f);
    CHECK(shipped.manifest->radio.max > shipped.manifest->radio.reference);
    const setting_definition* volume = find_setting(shipped_content().settings, setting_radio_volume);
    REQUIRE(volume != nullptr);
    CHECK(volume->default_value == 70);

    audio_levels levels;
    levels.master = 0.5f;
    levels.radio = 0.4f;
    CHECK(near(played_radio_gain(levels), 0.2f));
    const settings_values values = adjust_setting({}, *volume, -2);
    CHECK(near(audio_levels_from_settings(values, shipped_content().settings).radio, 0.5f));

    CHECK(!parse_audio_manifest(R"({ "voices": { "channels": 16, "loops": 4 },
        "underwater": { "cutoff_hz": 400, "gain": 0.5, "glide_seconds": 0.2 },
        "sounds": [ { "id": "a", "file": "a.wav", "placed": false } ] })").manifest);
}
