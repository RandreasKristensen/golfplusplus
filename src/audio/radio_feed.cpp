#include "audio/radio_feed.h"

#include <utility>

radio_feed::radio_feed(radio_loader loader, const std::uint64_t seed)
    : loader_(std::move(loader)), playlist_(seed), worker_([this] { work(); }) {}

radio_feed::~radio_feed() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        quit_ = true;
    }
    wake_.notify_all();
    worker_.join();
}

// One job at a time, listing before loading; a newer request replaces one
// the worker has not started.
void radio_feed::work() {
    std::unique_lock<std::mutex> lock(mutex_);
    while (true) {
        wake_.wait(lock, [this] { return quit_ || list_job_ || load_job_; });
        if (quit_) {
            return;
        }
        if (list_job_) {
            const auto job = std::move(*list_job_);
            list_job_.reset();
            lock.unlock();
            listing found{job.first, list_music_files(job.second)};
            lock.lock();
            listed_result_ = std::move(found);
        } else {
            const load_job job = std::move(*load_job_);
            load_job_.reset();
            lock.unlock();
            radio_song song = loader_(job.path);
            lock.lock();
            loaded_result_ = load_result{job.ticket, std::move(song)};
        }
    }
}

void radio_feed::set_folder(const std::filesystem::path& folder) {
    listed_ = false;
    playlist_.set_songs({});
    on_air_song_.reset();
    ready_.reset();
    requested_.reset();
    dismissed_ = true;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        list_job_ = std::make_pair(++listing_generation_, folder);
        load_job_.reset();
        loaded_result_.reset();
    }
    wake_.notify_all();
}

void radio_feed::play() {
    playing_ = true;
}

void radio_feed::stop() {
    playing_ = false;
}

void radio_feed::next() {
    playlist_.next();
    dismissed_ = true;
}

void radio_feed::back() {
    playlist_.back();
    dismissed_ = true;
}

void radio_feed::set_mix(const bool mix) {
    playlist_.set_mix(mix);
}

void radio_feed::on_air_failed() {
    if (on_air_) {
        playlist_.mark_failed(*on_air_);
        playlist_.next();
        on_air_.reset();
        on_air_song_.reset();
    }
}

std::string radio_feed::song_name() const {
    const std::optional<std::size_t> now = playlist_.current();
    return now ? song_display_name(playlist_.song(*now)) : std::string{};
}

void radio_feed::request(const std::size_t index) {
    if (requested_ == index) {
        return;
    }
    requested_ = index;
    requested_ticket_ = ++next_ticket_;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        load_job_ = load_job{requested_ticket_, playlist_.song(index)};
    }
    wake_.notify_all();
}

// Takes what the worker finished: the folder's songs, or a loaded song (a
// failed one is skipped from now on).
void radio_feed::collect() {
    std::optional<listing> found;
    std::optional<load_result> loaded;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        found = std::move(listed_result_);
        listed_result_.reset();
        loaded = std::move(loaded_result_);
        loaded_result_.reset();
    }
    if (found && found->generation == listing_generation_) {
        playlist_.set_songs(std::move(found->songs));
        listed_ = true;
        dismissed_ = true;
    }
    if (loaded && loaded->ticket == requested_ticket_ && requested_) {
        const std::size_t index = *requested_;
        requested_.reset();
        if (loaded->song) {
            ready_ = ready_song{index, std::move(loaded->song)};
        } else {
            playlist_.mark_failed(index);
            if (playlist_.current() == index) {
                playlist_.next();
            }
        }
    }
}

radio_step radio_feed::update(const bool song_ended) {
    radio_step step;
    collect();
    if (song_ended && on_air_) {
        on_air_.reset();
        on_air_song_.reset();
        playlist_.next();
    }

    const std::optional<std::size_t> now = playlist_.current();
    if (!playing_ || !playlist_.available() || !now) {
        if (on_air_) {
            step.stop = true;
            on_air_.reset();
            on_air_song_.reset();
        }
        return step;
    }

    const bool wanted_on_air = on_air_ == now && !dismissed_;
    if (!wanted_on_air) {
        if (ready_ && ready_->index == *now) {
            on_air_ = *now;
            on_air_song_ = ready_->song;
            step.start = std::move(ready_->song);
            ready_.reset();
            dismissed_ = false;
        } else {
            if (on_air_) {
                step.stop = true;
                on_air_.reset();
                on_air_song_.reset();
            }
            request(*now);
            return step;
        }
    }

    // On the air: have the song after it loaded by the time this one ends.
    const std::optional<std::size_t> after = playlist_.upcoming();
    if (ready_ && ready_->index != after) {
        ready_.reset();
    }
    if (after && !ready_) {
        request(*after);
    }
    return step;
}
