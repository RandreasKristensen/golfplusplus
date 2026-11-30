#pragma once

// What the mix sounds like with the camera under water: a low-pass filter and
// a level drop over everything heard, glided in and out. SDL-free; the audio
// engine runs it as the mixer's post-mix callback on the mixing thread.

#include <array>
#include <atomic>

// assets/sound/sounds.json "underwater".
struct underwater_sound {
    float cutoff_hz = 0.0f;       // low-pass corner when fully under
    float gain = 1.0f;            // level when fully under (0..1)
    float glide_seconds = 0.0f;   // dry to under or back
};

class underwater_filter {
public:
    // Not thread-safe: call with the mixer locked. Until
    // then the filter passes everything through.
    void configure(const underwater_sound& sound);
    // Safe from any thread.
    void set_target(bool underwater);
    // Mixing thread: filters interleaved float samples (full scale is 1.0)
    // at the mix's current `sample_rate` in place. Fully dry leaves them
    // untouched; the output device clips what rings past full scale.
    void process(float* samples, int frames, int channels, int sample_rate);

private:
    static constexpr int max_channels = 8;
    struct channel_state {
        double z1 = 0.0;
        double z2 = 0.0;
    };

    std::atomic<bool> underwater_{false};
    underwater_sound sound_;
    float wet_ = 0.0f;  // 0 dry .. 1 fully under
    std::array<channel_state, max_channels> state_{};
};
