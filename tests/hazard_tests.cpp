#include "doctest.h"

#include "game/content_files.h"
#include "game/play_area.h"
#include "renderer/terrain_render_mesh.h"
#include "renderer/water_batch.h"
#include "renderer/water_light.h"

#include "test_support.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>

namespace {
// A long flat hole with `zones` on it, as the shipped tuning builds it.
play_area flat_area(const std::vector<material_zone>& zones) {
    hole_data hole = straight_hole(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, 300.0f), 60.0f);
    hole.material_zones = zones;
    return hole_area(hole, shipped_content().tuning);
}

const terrain_zone_tuning& zone_tuning() {
    return shipped_content().tuning.terrain.zones;
}

// How far the ground at the zone's centre lies below the ground just outside
// its edge (at the edge itself the finer cells round the lip a little).
float carved(const play_area& area, const glm::vec3& centre, const float radius) {
    return terrain_height(area, centre + glm::vec3(radius + 1.0f, 0.0f, 0.0f)) - terrain_height(area, centre);
}
}

TEST_CASE("every bunker has one flat floor, its lip easing down over the lip's width") {
    const glm::vec3 small(-10.0f, 0.0f, 60.0f);
    const glm::vec3 large(10.0f, 0.0f, 150.0f);
    const play_area area = flat_area({circle_zone(material_zone_type::bunker, small, 3.0f),
                                      circle_zone(material_zone_type::bunker, large, 7.0f)});
    const terrain_zone_tuning& tuning = zone_tuning();
    REQUIRE(tuning.bunker_depth > 0.0f);
    REQUIRE(tuning.bunker_lip_meters < 3.0f);
    CHECK(near(carved(area, small, 3.0f), tuning.bunker_depth, 0.05f));
    CHECK(near(carved(area, large, 7.0f), tuning.bunker_depth, 0.05f));
    CHECK(near(terrain_height(area, large + glm::vec3(3.5f, 0.0f, 0.0f)), terrain_height(area, large), 0.02f));
    // Half the lip in, half as deep.
    CHECK(near(terrain_height(area, large + glm::vec3(8.0f, 0.0f, 0.0f)) -
                   terrain_height(area, large + glm::vec3(7.0f - 0.5f * tuning.bunker_lip_meters, 0.0f, 0.0f)),
               0.5f * tuning.bunker_depth, 0.1f));
}

TEST_CASE("overlapping bunkers carve one floor with no ridge between them") {
    const glm::vec3 centre(0.0f, 0.0f, 100.0f);
    const play_area area = flat_area({circle_zone(material_zone_type::bunker, centre - glm::vec3(4.0f, 0.0f, 0.0f), 5.0f),
                                      circle_zone(material_zone_type::bunker, centre + glm::vec3(4.0f, 0.0f, 0.0f), 5.0f)});
    const float floor = terrain_height(area, centre + glm::vec3(20.0f, 0.0f, 0.0f)) - zone_tuning().bunker_depth;
    for (float x = -6.0f; x <= 6.0f; x += 0.25f) {
        CHECK(near(terrain_height(area, centre + glm::vec3(x, 0.0f, 0.0f)), floor, 0.05f));
    }
}

TEST_CASE("a pond is shallow at its edge and deepest past its bank") {
    const terrain_zone_tuning& tuning = zone_tuning();
    const glm::vec3 pool(-12.0f, 0.0f, 60.0f);
    const glm::vec3 lake(0.0f, 0.0f, 180.0f);
    REQUIRE(near(tuning.water_bank_meters, 4.0f));
    const play_area area = flat_area({circle_zone(material_zone_type::water, pool, 2.0f),
                                      circle_zone(material_zone_type::water, lake, 20.0f)});
    REQUIRE(area.water_levels.size() == 2U);
    CHECK(near(area.water_levels[1] - terrain_height(area, lake), tuning.water_max_depth, 0.05f));
    CHECK(near(area.water_levels[1] - terrain_height(area, lake + glm::vec3(0.0f, 0.0f, 10.0f)), tuning.water_max_depth, 0.05f));
    // Half the bank in, half way between the least and most depth.
    CHECK(near(area.water_levels[0] - terrain_height(area, pool),
               0.5f * (tuning.water_min_depth + tuning.water_max_depth), 0.15f));
}

TEST_CASE("a lake is split finer only along its banks, its flat middle carved to full depth") {
    const terrain_zone_tuning& tuning = zone_tuning();
    const glm::vec3 centre(0.0f, 0.0f, 150.0f);
    const std::size_t dry = flat_area({}).ground.indices.size();
    const play_area small = flat_area({circle_zone(material_zone_type::water, centre, 20.0f)});
    const play_area large = flat_area({circle_zone(material_zone_type::water, centre, 40.0f)});
    // Twice the radius is twice the bank but four times the water.
    const float grown = static_cast<float>(large.ground.indices.size() - dry) / static_cast<float>(small.ground.indices.size() - dry);
    CHECK(grown < 2.6f);
    CHECK(near(large.water_levels[0] - terrain_height(large, centre), tuning.water_max_depth, 0.05f));
    CHECK(near(large.water_levels[0] - terrain_height(large, centre + glm::vec3(25.0f, 0.0f, 3.0f)), tuning.water_max_depth, 0.05f));
}

TEST_CASE("the ground has no step where a bowl's finer cells meet the rest") {
    const glm::vec3 centre(0.0f, 0.0f, 100.0f);
    const play_area area = flat_area({circle_zone(material_zone_type::bunker, centre, 5.0f)});
    float previous = terrain_height(area, centre - glm::vec3(20.0f, 0.0f, 0.0f));
    float worst = 0.0f;
    for (float x = -20.0f; x <= 20.0f; x += 0.1f) {
        const float height = terrain_height(area, centre + glm::vec3(x, 0.0f, 0.37f));
        worst = std::max(worst, std::abs(height - previous));
        previous = height;
    }
    // A 0.1 m step down the steepest of the lip (a smoothstep: 1.5 times its mean slope).
    const terrain_zone_tuning& tuning = zone_tuning();
    CHECK(worst < 0.1f * 1.5f * tuning.bunker_depth / tuning.bunker_lip_meters + 0.02f);
}

TEST_CASE("a pond fills its outline to just under its lowest rim, and overlapping zones are one pond") {
    const glm::vec3 a(-6.0f, 0.0f, 120.0f);
    const glm::vec3 b(6.0f, 0.0f, 120.0f);
    const play_area area = flat_area({circle_zone(material_zone_type::water, a, 9.0f),
                                      circle_zone(material_zone_type::water, b, 9.0f),
                                      circle_zone(material_zone_type::bunker, glm::vec3(0.0f, 0.0f, 40.0f), 3.0f)});
    REQUIRE(area.water_levels.size() == 3U);
    CHECK(area.water_levels[0] == area.water_levels[1]);
    // Under the rim by its straight bank's rise over a fine cell's diagonal.
    const float rim = terrain_height(area, a + glm::vec3(-12.0f, 0.0f, 0.0f));
    const float most_freeboard = zone_tuning().water_edge_slope * shipped_content().tuning.terrain.zone_cell_size * 1.41421356f;
    CHECK(area.water_levels[0] < rim - 0.5f * most_freeboard + 0.02f);
    CHECK(area.water_levels[0] > rim - most_freeboard - 0.02f);
    const terrain_sample middle = sample_area(area, glm::vec3(0.0f, 0.0f, 120.0f));
    REQUIRE(middle.material == terrain_material::water);
    CHECK(near(middle.water_level, area.water_levels[0]));
    CHECK(middle.point.y < middle.water_level - 1.0f);

    CHECK(under_water(area, glm::vec3(a.x, middle.water_level - 0.5f, a.z)));
    CHECK(!under_water(area, glm::vec3(a.x, middle.water_level + 0.5f, a.z)));
    CHECK(!under_water(area, glm::vec3(0.0f, -5.0f, 40.0f)));  // a bunker is not water

    // Its surface is drawn flat at that level.
    const render_water water = build_render_water(area, 3);
    REQUIRE(!water.triangles.empty());
    CHECK(water.triangles.size() % 3U == 0U);
    CHECK(std::all_of(water.triangles.begin(), water.triangles.end(),
                      [&](const render_water_vertex& v) { return near(v.position.y, area.water_levels[0]); }));
}

TEST_CASE("a pond's water meets its bank at its outline, with no dry ground below its level beside it") {
    const glm::vec3 centre(0.0f, 0.0f, 120.0f);
    const float radius = 10.0f;
    const play_area area = flat_area({circle_zone(material_zone_type::water, centre, radius)});
    REQUIRE(area.water_levels.size() == 1U);
    const float level = area.water_levels[0];
    const terrain_zone_tuning& tuning = zone_tuning();
    REQUIRE(tuning.water_shore_meters > 0.5f);
    for (float out = 0.05f; out <= tuning.water_shore_meters + 1.0f; out += 0.1f) {
        for (const glm::vec3 way : {glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(0.6f, 0.0f, 0.8f)}) {
            CHECK(terrain_height(area, centre + way * (radius + out)) >= level - 0.01f);
        }
    }
    // Its surface lies only over ground below it and ends on the outline itself.
    const render_water water = build_render_water(area, 1);
    REQUIRE(!water.triangles.empty());
    float reach = 0.0f;
    for (const render_water_vertex& vertex : water.triangles) {
        const glm::vec3& point = vertex.position;
        CHECK(terrain_height(area, point) <= level + 0.01f);
        reach = std::max(reach, glm::length(glm::vec2(point.x - centre.x, point.z - centre.z)));
    }
    CHECK(reach > radius - 0.05f);
    CHECK(reach < radius + 0.05f);
}

TEST_CASE("a pond's fetch is nothing on its upwind shore and its width on the downwind one") {
    const glm::vec3 centre(0.0f, 0.0f, 120.0f);
    const float radius = 10.0f;
    const play_area area = flat_area({circle_zone(material_zone_type::water, centre, radius)});
    const render_water water = build_render_water(area, 1);
    REQUIRE(!water.triangles.empty());
    // Direction 0 blows towards +X: the west shore is upwind, the east downwind.
    const render_water_vertex* west = &water.triangles.front();
    const render_water_vertex* east = &water.triangles.front();
    for (const render_water_vertex& vertex : water.triangles) {
        west = vertex.position.x < west->position.x ? &vertex : west;
        east = vertex.position.x > east->position.x ? &vertex : east;
    }
    CHECK(west->fetch[0] < 2.0f);
    CHECK(east->fetch[0] > 1.6f * radius);
    // The wind turned round, the shores swap.
    CHECK(east->fetch[4] < 2.0f);
    CHECK(west->fetch[4] > 1.6f * radius);
    // Between the two kept directions, the fetch is between theirs.
    const float between = water_fetch_toward(east->fetch, glm::vec2(1.0f, 0.4142f));
    CHECK(between <= std::max(east->fetch[0], east->fetch[1]) + 0.01f);
    CHECK(between >= std::min(east->fetch[0], east->fetch[1]) - 0.01f);
}

TEST_CASE("a pond's surface knows how far each point is from its shore, and the shader softens the reflection there") {
    const glm::vec3 centre(0.0f, 0.0f, 150.0f);
    const float radius = 12.0f;
    const play_area area = flat_area({circle_zone(material_zone_type::water, centre, radius)});
    const render_water water = build_render_water(area, 1);
    REQUIRE(!water.triangles.empty());
    float nearest = 1.0f;
    float farthest = 0.0f;
    for (const render_water_vertex& vertex : water.triangles) {
        const float from_middle = glm::length(glm::vec2(vertex.position.x - centre.x, vertex.position.z - centre.z));
        // The outline is a polygon round the circle: within a few centimetres of it.
        CHECK(std::abs(vertex.shore - (radius - from_middle)) < 0.1f);
        CHECK(vertex.shore >= 0.0f);
        nearest = std::min(nearest, vertex.shore);
        farthest = std::max(farthest, vertex.shore);
    }
    CHECK(nearest < 0.01f);
    CHECK(farthest > 2.0f);
    const std::optional<std::string> frag = read_text_file(std::filesystem::path(asset_root()) / "picture" / "shaders" / "water.frag");
    REQUIRE(frag.has_value());
    CHECK(frag->find("float shore = 1.0 - smoothstep(0.0, u_shore_soft, v_shore);") != std::string::npos);
    CHECK(frag->find("float own = max(masked, shore);") != std::string::npos);
}

TEST_CASE("a pond's bed carries its depth under the pond's level, exact across each triangle, and the ground under it stays grass") {
    const glm::vec3 centre(0.0f, 0.0f, 150.0f);
    const play_area area = flat_area({circle_zone(material_zone_type::water, centre, 20.0f)});
    const ground_colors& colors = test_scene_colors().ground;
    // The ground under the overlay: the bank's grass with no blades, so no mud
    // shows past the outline on a triangle across it.
    const render_static_mesh ground = make_terrain_render_mesh({&area.ground}, 1U, colors, ground_light_bake{}, nullptr);
    REQUIRE(ground.vertices.size() == area.ground.vertices.size());
    bool any_water = false;
    for (std::size_t i = 0; i < ground.vertices.size(); ++i) {
        CHECK(!ground.vertices[i].pond_bed());
        if (area.ground.vertices[i].material == terrain_material::water) {
            CHECK(ground.vertices[i].blades() == 0.0f);
            CHECK(glm::length(ground.vertices[i].color() - colors.rough) < 0.01f);
            any_water = true;
        }
    }
    CHECK(any_water);
    // The overlay's bed: every water vertex marked, its depth the pond's level
    // less its height, so the depth the shader interpolates at any point of a
    // triangle is that point's depth (the triangles are flat).
    const render_static_mesh bed = make_terrain_render_mesh({&area.material_overlay}, 1U, colors, ground_light_bake{}, &area);
    REQUIRE(bed.vertices.size() == area.material_overlay.vertices.size());
    const float level = area.water_levels[0];
    const float step = render_terrain_vertex::pond_depth_range / 255.0f;
    float edge_depth = 1.0f;
    int beds = 0;
    for (std::size_t i = 0; i < bed.vertices.size(); ++i) {
        const terrain_vertex& vertex = area.material_overlay.vertices[i];
        if (vertex.material != terrain_material::water) { continue; }
        REQUIRE(bed.vertices[i].pond_bed());
        CHECK(bed.vertices[i].blades() == 0.0f);
        CHECK(std::abs(bed.vertices[i].pond_depth() - std::clamp(level - vertex.position.y, 0.0f, render_terrain_vertex::pond_depth_range)) <= 0.5f * step + 1.0e-5f);
        if (zone_edge_distance(area.zones[0], vertex.position) < 0.001f) { edge_depth = std::min(edge_depth, bed.vertices[i].pond_depth()); }
        ++beds;
    }
    CHECK(beds > 0);
    CHECK(edge_depth <= step);
    for (std::size_t i = 0; i + 2 < bed.indices.size(); i += 3) {
        const std::array<std::uint32_t, 3> corner{bed.indices[i], bed.indices[i + 1], bed.indices[i + 2]};
        if (!bed.vertices[corner[0]].pond_bed()) { continue; }
        glm::vec3 middle(0.0f);
        float depth = 0.0f;
        for (const std::uint32_t c : corner) {
            REQUIRE(bed.vertices[c].pond_bed());
            middle += bed.vertices[c].position / 3.0f;
            depth += bed.vertices[c].pond_depth() / 3.0f;
        }
        if (level - middle.y < render_terrain_vertex::pond_depth_range) { CHECK(std::abs(depth - (level - middle.y)) <= step); }
    }
}

TEST_CASE("the terrain shaders turn a bed's depth to mud as the vertex stores it") {
    const std::optional<std::string> vert = read_text_file(std::filesystem::path(asset_root()) / "picture" / "shaders" / "terrain.vert");
    const std::optional<std::string> frag = read_text_file(std::filesystem::path(asset_root()) / "picture" / "shaders" / "terrain.frag");
    REQUIRE(vert.has_value());
    REQUIRE(frag.has_value());
    char range[64] = {};
    std::snprintf(range, sizeof range, "const float pond_depth_range = %.1f;", static_cast<double>(render_terrain_vertex::pond_depth_range));
    CHECK(vert->find(range) != std::string::npos);
    CHECK(vert->find("bool bed = a_normal.w > 0.5;") != std::string::npos);
    CHECK(frag->find("smoothstep(0.0, pond_bed_fade_meters, v_pond_depth)") != std::string::npos);
    render_terrain_vertex v;
    v.set_pond_depth(0.5f);
    v.set_normal(glm::vec3(0.0f, 1.0f, 0.0f));
    CHECK(v.pond_bed());
    CHECK(!render_terrain_vertex{}.pond_bed());
}
