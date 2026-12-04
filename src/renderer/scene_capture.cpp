#include "renderer/scene_capture.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

namespace {
constexpr glm::vec3 luma_weights{0.2126f, 0.7152f, 0.0722f};

json vec3_json(const glm::vec3& value) {
    return json::array({value.x, value.y, value.z});
}

float luma(const glm::vec3& color) {
    return color.r * luma_weights.r + color.g * luma_weights.g + color.b * luma_weights.b;
}

bool finite(const glm::vec4& pixel) {
    return std::isfinite(pixel.r) && std::isfinite(pixel.g) && std::isfinite(pixel.b);
}

parsed<scene_capture> missing(const char* field) {
    return {std::nullopt, std::string(field) + ": missing or out of range"};
}
}

json scene_capture_json(const scene_capture& capture) {
    return json{{"course", capture.course},
                {"eye", vec3_json(capture.eye)},
                {"target", vec3_json(capture.target)},
                {"fov_degrees", capture.fov_degrees},
                {"clock_seconds", capture.clock_seconds},
                {"hour", capture.hour},
                {"date", capture.date},
                {"weather",
                 {{"cloud", capture.weather.cloud},
                  {"rain", capture.weather.rain},
                  {"fog", capture.weather.fog},
                  {"rainbow", capture.weather.rainbow},
                  {"wetness", capture.weather.wetness},
                  {"thunder", capture.weather.thunder}}},
                {"wind", vec3_json(capture.wind)},
                {"magnification", capture.magnification},
                {"scene_lines", capture.scene_lines},
                {"window_width", capture.window_width},
                {"window_height", capture.window_height}};
}

parsed<scene_capture> read_scene_capture(const json& value) {
    scene_capture capture;
    const std::optional<std::string> course = json_string(value, "course");
    if (!course) { return missing("course"); }
    capture.course = *course;
    for (const auto& [key, field] : {std::pair<const char*, glm::vec3*>{"eye", &capture.eye}, {"target", &capture.target},
                                     {"wind", &capture.wind}}) {
        const std::optional<glm::vec3> read = json_vec3(value, key);
        if (!read) { return missing(key); }
        *field = *read;
    }
    const json* weather = json_object(value, "weather");
    if (weather == nullptr) { return missing("weather"); }
    for (const auto& [key, field] : {std::pair<const char*, float*>{"cloud", &capture.weather.cloud}, {"rain", &capture.weather.rain},
                                     {"fog", &capture.weather.fog}, {"rainbow", &capture.weather.rainbow},
                                     {"wetness", &capture.weather.wetness}, {"thunder", &capture.weather.thunder}}) {
        const std::optional<float> read = json_float(*weather, key);
        if (!read) { return missing(key); }
        *field = *read;
    }
    for (const auto& [key, field] : {std::pair<const char*, float*>{"fov_degrees", &capture.fov_degrees},
                                     {"clock_seconds", &capture.clock_seconds}, {"hour", &capture.hour},
                                     {"magnification", &capture.magnification}}) {
        const std::optional<float> read = json_float(value, key);
        if (!read) { return missing(key); }
        *field = *read;
    }
    for (const auto& [key, field] : {std::pair<const char*, int*>{"scene_lines", &capture.scene_lines},
                                     {"window_width", &capture.window_width}, {"window_height", &capture.window_height}}) {
        const std::optional<int> read = json_int(value, key);
        if (!read || *read <= 0) { return missing(key); }
        *field = *read;
    }
    const std::optional<std::int64_t> date = value.contains("date") ? json_int64(value.at("date")) : std::nullopt;
    if (!date) { return missing("date"); }
    capture.date = *date;
    return {capture, {}};
}

hot_pixels find_hot_pixels(const std::vector<glm::vec4>& scene, const int width, const camcorder_style& style,
                           const float time_exposure, const std::size_t kept) {
    hot_pixels found;
    double sum = 0.0;
    std::size_t counted = 0;
    for (const glm::vec4& pixel : scene) {
        if (finite(pixel)) {
            sum += static_cast<double>(luma(glm::vec3(pixel)));
            ++counted;
        }
    }
    const float mean = counted > 0 ? static_cast<float>(sum / static_cast<double>(counted)) : 0.0f;
    found.exposure = time_exposure * std::clamp(style.middle_grey / std::max(mean, 0.0001f), std::exp2(style.iris_min_stops),
                                                std::exp2(style.iris_max_stops));
    std::vector<std::pair<float, std::size_t>> bad;
    for (std::size_t i = 0; i < scene.size(); ++i) {
        if (!finite(scene[i])) {
            ++found.non_finite;
            bad.push_back({std::numeric_limits<float>::infinity(), i});
        } else if (const float exposed = luma(glm::vec3(scene[i])) * found.exposure; exposed > style.smear_threshold) {
            ++found.over_smear;
            bad.push_back({exposed, i});
        }
    }
    const std::size_t shown = std::min(kept, bad.size());
    std::partial_sort(bad.begin(), bad.begin() + static_cast<std::ptrdiff_t>(shown), bad.end(),
                      [](const auto& a, const auto& b) { return a.first > b.first || (a.first == b.first && a.second < b.second); });
    const auto columns = static_cast<std::size_t>(std::max(1, width));
    for (std::size_t i = 0; i < shown; ++i) {
        const std::size_t at = bad[i].second;
        found.worst.push_back({static_cast<int>(at % columns), static_cast<int>(at / columns), glm::vec3(scene[at])});
    }
    return found;
}

json hot_pixels_json(const hot_pixels& found) {
    json worst = json::array();
    for (const hot_pixel& pixel : found.worst) {
        // A non-finite value has no JSON number: it is written as a string.
        json color = json::array();
        for (int i = 0; i < 3; ++i) {
            const float channel = pixel.color[i];
            color.push_back(std::isfinite(channel) ? json(channel) : json(std::isnan(channel) ? "nan" : channel > 0.0f ? "inf" : "-inf"));
        }
        worst.push_back({{"x", pixel.x}, {"y", pixel.y}, {"color", color}});
    }
    return json{{"non_finite", found.non_finite}, {"over_smear", found.over_smear}, {"exposure", found.exposure}, {"worst", worst}};
}
