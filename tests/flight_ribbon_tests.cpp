#include "doctest.h"

#include "renderer/flight_ribbon.h"

#include "test_support.h"

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec4.hpp>

#include <cmath>
#include <vector>

namespace {

const glm::vec2 target_size(640.0f, 360.0f);

struct camera {
    glm::mat4 view;
    glm::mat4 proj;
};

camera test_camera() {
    return camera{glm::lookAt(glm::vec3(0.0f, 1.5f, 5.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f)),
                  glm::perspective(glm::radians(60.0f), target_size.x / target_size.y, 0.1f, 500.0f)};
}

glm::vec4 clip_of(const camera& eye, const glm::vec3& world) {
    return eye.proj * eye.view * glm::vec4(world, 1.0f);
}

glm::vec2 pixel_of(const camera& eye, const glm::vec3& world) {
    const glm::vec4 clip = clip_of(eye, world);
    return (glm::vec2(clip) / clip.w * 0.5f + 0.5f) * target_size;
}

std::vector<glm::vec3> line(const glm::vec3& from, const glm::vec3& to, const int points) {
    std::vector<glm::vec3> line;
    for (int i = 0; i < points; ++i) {
        line.push_back(from + (to - from) * (static_cast<float>(i) / static_cast<float>(points - 1)));
    }
    return line;
}

}  // namespace

constexpr float width = 6.0f;

TEST_CASE("a flight ribbon across the view is its width in pixels, up and down the screen") {
    const camera eye = test_camera();
    const std::vector<glm::vec3> ribbon =
        flight_ribbon(line(glm::vec3(-2.0f, 0.0f, 0.0f), glm::vec3(2.0f, 0.0f, 0.0f), 5), eye.view, eye.proj,
                      target_size, width);
    REQUIRE(ribbon.size() == 4 * 6);
    // A segment's first two corners are its start pushed either way.
    const glm::vec2 below = pixel_of(eye, ribbon[0]);
    const glm::vec2 above = pixel_of(eye, ribbon[1]);
    CHECK(near(glm::length(above - below), width, 0.1f));
    CHECK(std::abs(above.x - below.x) < 0.05f);
    CHECK(above.y > below.y);
}

TEST_CASE("a flight ribbon flying away is widened sideways, as wide far off as near") {
    const camera eye = test_camera();
    const std::vector<glm::vec3> ribbon =
        flight_ribbon(line(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, -200.0f), 9), eye.view, eye.proj,
                      target_size, width);
    REQUIRE(ribbon.size() == 8 * 6);
    for (const std::size_t corner : {std::size_t{0}, ribbon.size() - 6}) {
        const glm::vec2 one = pixel_of(eye, ribbon[corner]);
        const glm::vec2 other = pixel_of(eye, ribbon[corner + 1]);
        CHECK(near(glm::length(other - one), width, 0.1f));
        CHECK(std::abs(other.y - one.y) < 0.05f);
    }
}

TEST_CASE("a flight ribbon is cut off behind the eye") {
    const camera eye = test_camera();
    const std::vector<glm::vec3> ribbon =
        flight_ribbon(line(glm::vec3(0.0f, 1.0f, 20.0f), glm::vec3(0.0f, 0.0f, -20.0f), 9), eye.view, eye.proj,
                      target_size, width);
    REQUIRE(!ribbon.empty());
    for (const glm::vec3& corner : ribbon) {
        CHECK(clip_of(eye, corner).w > 0.04f);
    }
}
