#include "game/radio_playlist.h"

#include <algorithm>
#include <cctype>
#include <numeric>
#include <system_error>
#include <utility>

namespace {
bool is_digit(const char c) {
    return std::isdigit(static_cast<unsigned char>(c)) != 0;
}

char lower(const char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool playable_extension(const std::filesystem::path& path) {
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(), lower);
    return extension == ".mp3" || extension == ".ogg" || extension == ".wav";
}

// Compares the digit run at a[i..] with the one at b[j..] by value (-1, 0, 1); both advance past it.
int compare_number(const std::string& a, std::size_t& i, const std::string& b, std::size_t& j) {
    std::size_t end_a = i;
    std::size_t end_b = j;
    while (end_a < a.size() && is_digit(a[end_a])) {
        ++end_a;
    }
    while (end_b < b.size() && is_digit(b[end_b])) {
        ++end_b;
    }
    std::size_t start_a = i;
    std::size_t start_b = j;
    while (start_a + 1 < end_a && a[start_a] == '0') {
        ++start_a;
    }
    while (start_b + 1 < end_b && b[start_b] == '0') {
        ++start_b;
    }
    i = end_a;
    j = end_b;
    const std::size_t length_a = end_a - start_a;
    const std::size_t length_b = end_b - start_b;
    if (length_a != length_b) {
        return length_a < length_b ? -1 : 1;
    }
    const int digits = a.compare(start_a, length_a, b, start_b, length_b);
    return digits < 0 ? -1 : digits > 0 ? 1 : 0;
}

std::uint64_t splitmix64(std::uint64_t& state) {
    state += 0x9E3779B97F4A7C15ULL;
    std::uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
}

std::filesystem::path music_folder_path(const std::filesystem::path& save_root) {
    return save_root / "music";
}

std::vector<std::filesystem::path> list_music_files(const std::filesystem::path& folder) {
    std::vector<std::pair<std::string, std::filesystem::path>> found;
    std::error_code error;
    std::filesystem::recursive_directory_iterator it(folder, std::filesystem::directory_options::skip_permission_denied, error);
    const std::filesystem::recursive_directory_iterator end;
    while (!error && it != end) {
        std::error_code entry_error;
        if (it->is_regular_file(entry_error) && !entry_error && playable_extension(it->path())) {
            found.emplace_back(it->path().lexically_relative(folder).generic_u8string(), it->path());
        }
        it.increment(error);
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return natural_less(a.first, b.first); });
    std::vector<std::filesystem::path> files;
    files.reserve(found.size());
    for (auto& entry : found) {
        files.push_back(std::move(entry.second));
    }
    return files;
}

bool natural_less(const std::string& a, const std::string& b) {
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < a.size() && j < b.size()) {
        if (is_digit(a[i]) && is_digit(b[j])) {
            if (const int order = compare_number(a, i, b, j); order != 0) {
                return order < 0;
            }
            continue;
        }
        const char ca = lower(a[i]);
        const char cb = lower(b[j]);
        if (ca != cb) {
            return ca < cb;
        }
        ++i;
        ++j;
    }
    if (i == a.size() && j == b.size()) {
        return a < b;  // the same but for case or leading zeros: still a strict order
    }
    return i == a.size();
}

std::string song_display_name(const std::filesystem::path& song) {
    return song.stem().generic_u8string();
}

radio_playlist::radio_playlist(const std::uint64_t seed) : state_(seed) {}

std::uint64_t radio_playlist::random() {
    return splitmix64(state_);
}

std::vector<std::size_t> radio_playlist::natural_order() const {
    std::vector<std::size_t> order(songs_.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    return order;
}

// Fisher-Yates from the playlist's own generator, so a seed gives one order everywhere.
std::vector<std::size_t> radio_playlist::shuffled_order(const std::optional<std::size_t> avoid_first) {
    std::vector<std::size_t> order = natural_order();
    for (std::size_t i = order.size(); i > 1; --i) {
        std::swap(order[i - 1], order[random() % i]);
    }
    if (avoid_first && order.size() > 1 && order.front() == *avoid_first) {
        std::swap(order.front(), order.back());
    }
    return order;
}

std::vector<std::size_t> radio_playlist::pass(const std::optional<std::size_t> avoid_first) {
    return mix_ ? shuffled_order(avoid_first) : natural_order();
}

const std::vector<std::size_t>& radio_playlist::following_pass() {
    if (next_pass_.empty()) {
        next_pass_ = pass(current());
    }
    return next_pass_;
}

void radio_playlist::set_songs(std::vector<std::filesystem::path> songs) {
    songs_ = std::move(songs);
    failed_.assign(songs_.size(), false);
    order_ = pass(std::nullopt);
    next_pass_.clear();
    position_ = 0;
}

void radio_playlist::set_mix(const bool mix) {
    if (mix == mix_) {
        return;
    }
    const std::optional<std::size_t> now = current();
    mix_ = mix;
    next_pass_.clear();
    if (!now) {
        order_ = pass(std::nullopt);
        position_ = 0;
    } else if (mix_) {
        std::vector<std::size_t> rest = shuffled_order(std::nullopt);
        rest.erase(std::find(rest.begin(), rest.end(), *now));
        order_ = {*now};
        order_.insert(order_.end(), rest.begin(), rest.end());
        position_ = 0;
    } else {
        order_ = natural_order();
        position_ = *now;
    }
}

bool radio_playlist::available() const {
    return std::find(failed_.begin(), failed_.end(), false) != failed_.end();
}

std::optional<std::size_t> radio_playlist::current() const {
    if (position_ >= order_.size()) {
        return std::nullopt;
    }
    return order_[position_];
}

std::optional<radio_playlist::step> radio_playlist::find_next() {
    if (!available()) {
        return std::nullopt;
    }
    for (std::size_t p = position_ + 1; p < order_.size(); ++p) {
        if (!failed_[order_[p]]) {
            return step{p, false};
        }
    }
    const std::vector<std::size_t>& later = following_pass();
    for (std::size_t p = 0; p < later.size(); ++p) {
        if (!failed_[later[p]]) {
            return step{p, true};
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> radio_playlist::upcoming() {
    const std::optional<step> found = find_next();
    if (!found) {
        return std::nullopt;
    }
    return found->new_pass ? next_pass_[found->position] : order_[found->position];
}

void radio_playlist::next() {
    const std::optional<step> found = find_next();
    if (!found) {
        return;
    }
    if (found->new_pass) {
        order_ = std::move(next_pass_);
        next_pass_.clear();
    }
    position_ = found->position;
}

void radio_playlist::back() {
    for (std::size_t p = position_; p > 0; --p) {
        if (!failed_[order_[p - 1]]) {
            position_ = p - 1;
            return;
        }
    }
}

void radio_playlist::mark_failed(const std::size_t index) {
    if (index < failed_.size()) {
        failed_[index] = true;
    }
}
