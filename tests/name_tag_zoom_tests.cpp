#include "doctest.h"

#include "renderer/hud_overlay.h"
#include "renderer/online_overlay.h"
#include "renderer/rangefinder_overlay.h"

#include "test_support.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

namespace {
constexpr float zoom = 3.0f;
constexpr float fov_degrees = 60.0f;
constexpr float depth_meters = 50.0f;
constexpr float disc_radius = 0.90f;
constexpr float rim_inset_pixels = 3.0f;
// A tag's box is this tall in clip y, standing on the tag's projected point.
constexpr float tag_box_height = 0.052f;

// The camera at the origin looking down +Z, as the picture sees it at one overlay size: the main view and, scaled
// as the eyepiece scales it, the zoomed one.
struct scene {
    overlay_grid grid;
    glm::mat4 main_view_proj;
    glm::mat4 zoomed_view_proj;
    float x_per_y;

    explicit scene(const overlay_grid size) : grid(size) {
        const float aspect = static_cast<float>(size.width) / static_cast<float>(size.height);
        x_per_y = 1.0f / aspect;
        const glm::mat4 view = glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 proj = glm::perspective(glm::radians(fov_degrees), aspect, 0.1f, 1000.0f);
        main_view_proj = proj * view;
        proj[0][0] *= zoom;
        proj[1][1] *= zoom;
        zoomed_view_proj = proj * view;
    }

    // The world point that shows at `ndc` of the main view, `depth_meters` ahead (+X is screen left).
    glm::vec3 point_at(const glm::vec2 ndc) const {
        const float half_height = depth_meters * std::tan(glm::radians(fov_degrees) * 0.5f);
        return glm::vec3(-ndc.x * half_height / x_per_y, ndc.y * half_height, depth_meters);
    }
    // A spot `across` and `up` from the eyepiece's middle, each a share of its radius, round at any aspect.
    glm::vec2 in_disc(const float across, const float up) const { return glm::vec2(across * x_per_y, up) * disc_radius; }

    float pixel() const { return 2.0f / static_cast<float>(grid.width); }
    bool inside_disc(const glm::vec2 p, const float inset_pixels) const {
        const float limit = disc_radius - inset_pixels * 2.0f / static_cast<float>(grid.height);
        return glm::length(glm::vec2(p.x / x_per_y, p.y)) <= limit;
    }
};

glm::vec2 seen_through(const glm::mat4& view_proj, const glm::vec3& at) {
    const glm::vec4 clip = view_proj * glm::vec4(at, 1.0f);
    return glm::vec2(clip.x, clip.y) / clip.w;
}

overlay_batch draw_tag(const scene& view, const glm::vec3& at, const std::optional<float> magnification, const char* name = "WWWW") {
    overlay_batch batch;
    batch.grid = view.grid;
    const std::vector<render_name_tag> tags{render_name_tag{at, name, player_relationship::unknown, {}}};
    draw_name_tags(batch, shipped_text_assets(), tags, view.main_view_proj, magnification);
    return batch;
}

struct drawn_bounds {
    glm::vec2 low{1e9f};
    glm::vec2 high{-1e9f};
    glm::vec2 centre() const { return (low + high) * 0.5f; }
};

drawn_bounds bounds_of(const overlay_batch& batch) {
    drawn_bounds bounds;
    for (const overlay_vertex& v : batch.vertices) {
        bounds.low = glm::min(bounds.low, v.position);
        bounds.high = glm::max(bounds.high, v.position);
    }
    return bounds;
}

bool same_vertices(const overlay_batch& a, const overlay_batch& b) {
    return a.vertices.size() == b.vertices.size() &&
           std::equal(a.vertices.begin(), a.vertices.end(), b.vertices.begin(), [](const overlay_vertex& x, const overlay_vertex& y) {
               return x.position == y.position && x.color == y.color;
           });
}

const std::vector<overlay_grid> overlay_sizes{{640, 480}, {1120, 480}};
}

TEST_CASE("the eyepiece's projection and round view are the zoomed picture's, at any aspect") {
    for (const overlay_grid size : overlay_sizes) {
        const scene view(size);
        const glm::vec2 main_ndc = view.in_disc(0.2f, -0.1f);
        const glm::vec3 at = view.point_at(main_ndc);
        const glm::vec2 expected = seen_through(view.zoomed_view_proj, at);
        CHECK(near(expected.x, main_ndc.x * zoom, 1e-4f));
        const std::optional<glm::vec2> shown = project_through_eyepiece(view.main_view_proj, zoom, at);
        REQUIRE(shown.has_value());
        CHECK(near(shown->x, expected.x, 1e-4f));
        CHECK(near(shown->y, expected.y, 1e-4f));
        CHECK(!project_through_eyepiece(view.main_view_proj, zoom, glm::vec3(0.0f, 0.0f, -5.0f)).has_value());

        CHECK(in_eyepiece_view(size, view.in_disc(0.99f, 0.0f)));
        CHECK(in_eyepiece_view(size, view.in_disc(0.0f, -0.99f)));
        CHECK(!in_eyepiece_view(size, view.in_disc(1.01f, 0.0f)));
        CHECK(!in_eyepiece_view(size, view.in_disc(0.0f, 1.01f)));
        CHECK(!in_eyepiece_view(size, view.in_disc(0.75f, 0.75f)));
        CHECK(in_eyepiece_view(size, view.in_disc(0.99f, 0.0f), 0.0f));
        CHECK(!in_eyepiece_view(size, view.in_disc(0.99f, 0.0f), 20.0f));
    }
}

TEST_CASE("a name in the eyepiece's view sits over the zoomed figure, at the zoomed height, mirrored with it") {
    for (const overlay_grid size : overlay_sizes) {
        const scene view(size);
        for (const float side : {1.0f, -1.0f}) {
            const glm::vec2 main_ndc = view.in_disc(0.1f * side, 0.12f);
            const glm::vec3 figure = view.point_at(main_ndc);
            const glm::vec2 zoomed = seen_through(view.zoomed_view_proj, figure);
            REQUIRE(view.inside_disc(zoomed, rim_inset_pixels + 12.0f));

            const overlay_batch tag = draw_tag(view, figure, zoom);
            REQUIRE(!tag.vertices.empty());
            const drawn_bounds label = bounds_of(tag);
            CHECK(std::abs(label.centre().x - zoomed.x) < 2.0f * view.pixel());
            CHECK(std::abs(label.centre().x - main_ndc.x) > 10.0f * view.pixel());
            CHECK(label.low.y >= zoomed.y - view.pixel());
            CHECK(label.high.y <= zoomed.y + tag_box_height + view.pixel());
            CHECK(std::abs(label.low.y - main_ndc.y) > tag_box_height);
            CHECK((label.centre().x > 0.0f) == (side > 0.0f));
        }
    }
}

TEST_CASE("a name over the main view outside the eyepiece's view is drawn where it always was") {
    for (const overlay_grid size : overlay_sizes) {
        const scene view(size);
        const glm::vec2 main_ndc = view.in_disc(0.8f, 0.7f);
        REQUIRE(!view.inside_disc(main_ndc, 0.0f));
        const glm::vec3 figure = view.point_at(main_ndc);

        const overlay_batch up = draw_tag(view, figure, zoom);
        const overlay_batch down = draw_tag(view, figure, std::nullopt);
        REQUIRE(!down.vertices.empty());
        CHECK(same_vertices(up, down));
        const drawn_bounds label = bounds_of(up);
        CHECK(std::abs(label.centre().x - main_ndc.x) < 2.0f * view.pixel());
        CHECK(label.low.y >= main_ndc.y - view.pixel());
        CHECK(label.high.y <= main_ndc.y + tag_box_height + view.pixel());
    }
}

TEST_CASE("a name whose figure the zoom throws out of the eyepiece's view is not drawn") {
    for (const overlay_grid size : overlay_sizes) {
        const scene view(size);
        // In the view without the zoom, out of it with.
        for (const glm::vec2 main_ndc : {view.in_disc(0.35f, 0.0f), view.in_disc(0.0f, -0.35f), view.in_disc(0.4f, 0.4f)}) {
            REQUIRE(view.inside_disc(main_ndc, 0.0f));
            REQUIRE(!view.inside_disc(seen_through(view.zoomed_view_proj, view.point_at(main_ndc)), 0.0f));
            CHECK(draw_tag(view, view.point_at(main_ndc), zoom).vertices.empty());
            CHECK(!draw_tag(view, view.point_at(main_ndc), std::nullopt).vertices.empty());
        }
    }
}

TEST_CASE("a name over the eyepiece's rim keeps only the part inside it") {
    for (const overlay_grid size : overlay_sizes) {
        const scene view(size);
        const glm::vec2 main_ndc = view.in_disc(0.32f, 0.0f);
        const glm::vec3 figure = view.point_at(main_ndc);
        const glm::vec2 zoomed = seen_through(view.zoomed_view_proj, figure);
        REQUIRE(view.inside_disc(zoomed, 0.0f));

        const overlay_batch whole = draw_tag(view, figure, std::nullopt);
        const overlay_batch clipped = draw_tag(view, figure, zoom);
        REQUIRE(!clipped.vertices.empty());
        CHECK(clipped.vertices.size() < whole.vertices.size());
        CHECK(clipped.vertices.size() % overlay_vertices_per_quad == 0U);
        for (const overlay_vertex& v : clipped.vertices) {
            CHECK(view.inside_disc(v.position, rim_inset_pixels));
        }
        CHECK(bounds_of(clipped).low.x < zoomed.x);

        // One step further in, the whole name fits.
        const glm::vec3 inner = view.point_at(view.in_disc(0.2f, 0.0f));
        CHECK(draw_tag(view, inner, zoom).vertices.size() == draw_tag(view, inner, std::nullopt).vertices.size());
    }
}

TEST_CASE("the HUD names figures through the zoom only with the rangefinder up") {
    for (const overlay_grid size : overlay_sizes) {
        const scene view(size);
        const glm::vec3 figure = view.point_at(view.in_disc(0.1f, 0.12f));
        render_data data;
        data.name_tags.push_back(render_name_tag{figure, "WWWW", player_relationship::unknown, {}});
        data.rangefinder_eyepiece.magnification = zoom;
        for (const bool raised : {true, false}) {
            data.show_rangefinder = raised;
            overlay_batch hud;
            hud.grid = size;
            draw_hud(hud, shipped_text_assets(), data, view.main_view_proj);
            const overlay_batch tag = draw_tag(view, figure, raised ? std::optional<float>(zoom) : std::nullopt);
            REQUIRE(!tag.vertices.empty());
            REQUIRE(hud.vertices.size() >= tag.vertices.size());
            CHECK(std::equal(tag.vertices.begin(), tag.vertices.end(), hud.vertices.begin(),
                             [](const overlay_vertex& a, const overlay_vertex& b) { return a.position == b.position; }));
        }
        CHECK(!same_vertices(draw_tag(view, figure, zoom), draw_tag(view, figure, std::nullopt)));
    }
}
