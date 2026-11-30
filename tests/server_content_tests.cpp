#include "doctest.h"

#include "game/mode_dispatch.h"
#include "game/course_session.h"
#include "game/game_state.h"
#include "game/shot_simulation.h"
#include "game/tuning_loader.h"
#include "server_content.h"

#include "server_test_support.h"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <map>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <glm/trigonometric.hpp>

namespace {
bool same_shot(const shot_result& a, const shot_result& b) {
    if (a.rest_position != b.rest_position || a.holed != b.holed || a.duration != b.duration ||
        a.trajectory != b.trajectory || a.events.size() != b.events.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.events.size(); ++i) {
        if (a.events[i].time != b.events[i].time || a.events[i].kind != b.events[i].kind ||
            a.events[i].material != b.events[i].material) {
            return false;
        }
    }
    return true;
}

bool same_solids(const std::vector<solid>& a, const std::vector<solid>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].kind != b[i].kind || a[i].base != b[i].base || a[i].end != b[i].end || a[i].radius != b[i].radius ||
            a[i].height != b[i].height || a[i].stops_ball != b[i].stops_ball || a[i].restitution != b[i].restitution) {
            return false;
        }
    }
    return true;
}
}

TEST_CASE("the server loads the content it needs and only courses with a world") {
    const content_fixture fixture = fixture_content_files();
    const server_content_load_result loaded = parse_server_content(fixture.files);
    REQUIRE(loaded.content.has_value());
    CHECK(loaded.error.empty());
    CHECK(loaded.content->clubs.size() == shipped_content().clubs.size());
    CHECK(loaded.content->font.glyphs.size() > 26U);
    CHECK(loaded.content->favourite_colour_max ==
          find_setting(shipped_content().settings, setting_favourite_colour)->max);
    REQUIRE(loaded.content->skills.skills.size() == shipped_content().skills.skills.size());
    CHECK(loaded.content->skills.curves.size() == shipped_content().skills.curves.size());
    REQUIRE(loaded.content->courses.size() == 1U);
    CHECK(loaded.content->courses[0].id == fixture_hub_course().id);
    CHECK(find_server_course(*loaded.content, "missing") == nullptr);
}

TEST_CASE("missing server content is reported, not filled in") {
    content_fixture fixture = fixture_content_files();
    const std::string tuning_folder = std::string(tuning_path) + "/";
    for (auto it = fixture.files.begin(); it != fixture.files.end();) {
        it = it->first.compare(0, tuning_folder.size(), tuning_folder) == 0 ? fixture.files.erase(it) : std::next(it);
    }
    const server_content_load_result loaded = parse_server_content(fixture.files);
    CHECK(!loaded.content.has_value());
    CHECK(loaded.error.find(tuning_path) != std::string::npos);

    fixture = fixture_content_files();
    fixture.files.erase(curves_path);
    const server_content_load_result without_curves = parse_server_content(fixture.files);
    CHECK(!without_curves.content.has_value());
    CHECK(without_curves.error.find(curves_path) != std::string::npos);

    fixture = fixture_content_files();
    const server_content content = *parse_server_content(fixture.files).content;
    fixture.files.erase(std::string(fixture_hub_folder) + "/holes/test2.json");
    CHECK(!build_server_course(fixture.files, content, fixture_hub_course().id).has_value());
    CHECK(!build_server_course(fixture.files, content, "missing").has_value());
}

namespace {
// The fixture courses written under a fresh asset root, with `extra` (path
// under the root, text) beside them: the game's disk view of `extra`.
std::string course_root_with(const std::string& name, const std::map<std::string, std::string>& extra) {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / name;
    std::error_code error;
    std::filesystem::remove_all(root, error);
    const std::string fixture_manifest = std::string(fixture_hub_folder) + "/" + course_file_name;
    CHECK(replace_text_file(root / fixture_manifest, *read_text_file(std::filesystem::path(fixture_root()) / fixture_manifest)));
    for (const auto& [path, text] : extra) {
        CHECK(replace_text_file(root / path, text));
    }
    return root.string();
}

// What the server and the game each make of the fixture courses with `extra`.
std::pair<std::string, std::string> course_errors(const std::string& name, const std::map<std::string, std::string>& extra) {
    content_fixture fixture = fixture_content_files();
    for (const auto& [path, text] : extra) {
        fixture.files.emplace(path, text);
    }
    const server_content_load_result server = parse_server_content(fixture.files);
    const std::string root = course_root_with(name, extra);
    const parsed<std::vector<course_definition>> game = load_courses(root);
    std::error_code error;
    std::filesystem::remove_all(root, error);
    CHECK(!server.content);
    CHECK(!game.value);
    return {server.error, game.error};
}
}

TEST_CASE("the game and the server refuse a malformed or duplicate course manifest alike, naming it") {
    const std::string fixture_manifest = std::string(fixture_hub_folder) + "/" + course_file_name;
    const std::string broken = std::string(courses_path) + "/broken/" + course_file_name;
    const auto [server_broken, game_broken] = course_errors("golfpp_test_broken_course", {{broken, R"({"holes": ["a"]})"}});
    CHECK(server_broken == game_broken);
    CHECK(server_broken.rfind(broken + ": ", 0) == 0);

    const std::string twin = std::string(courses_path) + "/twin/" + course_file_name;
    const std::string copy = *read_text_file(std::filesystem::path(fixture_root()) / fixture_manifest);
    const auto [server_twin, game_twin] = course_errors("golfpp_test_twin_course", {{twin, copy}});
    CHECK(server_twin == game_twin);
    CHECK(server_twin.rfind(twin + ": id \"" + fixture_hub_course().id + "\"", 0) == 0);
    CHECK(server_twin.find(fixture_manifest) != std::string::npos);

    // Only the game can see a course folder without a manifest.
    const std::string root = course_root_with("golfpp_test_bare_course", {{std::string(courses_path) + "/bare/world.json", "{}"}});
    const parsed<std::vector<course_definition>> bare = load_courses(root);
    std::error_code error;
    std::filesystem::remove_all(root, error);
    CHECK(!bare.value);
    CHECK(bare.error == std::string(courses_path) + "/bare/" + course_file_name + ": cannot read");

    const parsed<std::vector<course_definition>> fixtures = load_courses(fixture_root());
    REQUIRE(fixtures.value);
    CHECK(fixtures.value->size() == 1U);
    CHECK(!parse_courses({}).value);
    CHECK(parse_courses({{"world/courses/x/holes/course.json", copy}}).error.rfind("world/courses/x/holes/course.json: ", 0) == 0);
}

TEST_CASE("content hash: shipped files match the server and game fingerprints") {
    content_fixture fixture;
    for (const char* folder : simulation_content_folders) {
        add_content_folder(fixture, asset_root(), folder);
    }
    fixture.texts[setting_definitions_path] = *read_text_file(std::filesystem::path(asset_root()) / setting_definitions_path);
    for (const auto& [path, text] : fixture.texts) {
        fixture.files.emplace(path, text);
    }
    const server_content_load_result loaded = parse_server_content(fixture.files);
    REQUIRE(loaded.content);
    CHECK(loaded.content->content_hash == shipped_content().content_hash);
    CHECK(!load_simulation_content_hash(fixture_root()));
}

TEST_CASE("content hash: rules, equipment, progression, fonts and every course file matter") {
    content_files files{{"play/tuning/ball.json", "{}"}, {"play/progression/skills.json", "[]"},
                        {"play/items/default_loadout.json", "{}"}, {"play/items/club/driver.json", "{}"},
                        {"interface/fonts/font.json", "{}"}, {"world/courses/test/course.json", "{}"},
                        {"world/courses/test/world.json", "{}"}, {"world/courses/test/holes/h01.json", "{}"}};
    const std::uint64_t hash = simulation_content_hash(files);
    for (const auto& [path, text] : files) {
        content_files changed = files;
        changed[path] = "{\"changed\":true}";
        CHECK(simulation_content_hash(changed) != hash);
        changed = files;
        changed.erase(path);
        CHECK(simulation_content_hash(changed) != hash);
        changed.emplace(path + ".json", text);
        CHECK(simulation_content_hash(changed) != hash);
    }
    files.emplace("world/courses/added/holes/h01.json", "{}");
    CHECK(simulation_content_hash(files) != hash);
    files.erase("world/courses/added/holes/h01.json");
    for (const char* path : {"picture/lighting.json", "sound/sounds.json", "interface/text/en.json", "play/online.json",
                             "world/courses/test/backdrops/a.png", "world/courses_extra/test.json"}) {
        files.emplace(path, "ignored");
    }
    CHECK(simulation_content_hash(files) == hash);
}

TEST_CASE("content hash: line endings agree and paths and file boundaries are framed") {
    CHECK(simulation_content_hash({{"play/tuning/a.json", "{\n}\n"}}) ==
          simulation_content_hash({{"play/tuning/a.json", "{\r\n}\r\n"}}));
    CHECK(simulation_content_hash({{"play/tuning/a.json", "\r"}}) !=
          simulation_content_hash({{"play/tuning/a.json", ""}}));
    CHECK(simulation_content_hash({{"play/tuning/a.json", "b"}}) !=
          simulation_content_hash({{"play/tuning/b.json", "a"}}));
    CHECK(simulation_content_hash({{"play/tuning/a.json", "play/tuning/b.json"}}) !=
          simulation_content_hash({{"play/tuning/a.json", ""}, {"play/tuning/b.json", ""}}));
}

// Both sides run natively here, so this proves the server builds the same
// course from the same content. Native against WASM floating point is checked
// by tooling/net/check_determinism.ps1.
TEST_CASE("the server builds each hole where the game plays it, and shots land in the same place") {
    const content_fixture fixture = fixture_content_files();
    const server_content content = *parse_server_content(fixture.files).content;
    const std::optional<server_course> course = build_server_course(fixture.files, content, fixture_hub_course().id);
    REQUIRE(course.has_value());
    REQUIRE(course->area.cups.size() == fixture_hub_course().holes.size());
    int tree_hits = 0;

    for (std::size_t i = 0; i < course->area.cups.size(); ++i) {
        game_state game = started_game(fixture_hub_course());
        REQUIRE(tee_up(game, i, false));
        constexpr std::int64_t shot_at = 1800000000000;
        shot_course client = current_shot_course(game);
        client.weather = course_weather_at(game, shot_at);
        const shot_course server = server_shot_course(*course, i, shot_at, {}, content);

        CHECK(server.hole.pin == client.hole.pin);
        CHECK(server.weather.wind == client.weather.wind);
        CHECK(server.weather.wetness == client.weather.wetness);
        CHECK(glm::length(server.weather.wind) > 0.0f);
        CHECK(same_solids(server.area.solids, client.area.solids));
        CHECK(course->holes[i].tee_position == game.holes[*game.ball->hole].tee_position);

        for (const float aim_off : {-25.0f, -15.0f, 15.0f, 25.0f}) {
            shot_setup input;
            input.ball_start = game.ball->position;
            input.aim_angle = wrap_angle(game.player.yaw + glm::radians(aim_off));
            input.club_id = "seven_iron";
            input = stocked(input, game, 0.85f);
            input.shot_at = shot_at;
            const shot_result on_client = simulate_shot(input, client, game.tuning, game.clubs);
            const shot_result on_server = simulate_shot(input, server, content.tuning, content.clubs);
            CHECK(on_client.duration > 0.0f);
            CHECK(same_shot(on_client, on_server));
            for (const shot_event& event : on_server.events) {
                tree_hits += event.kind == shot_event_kind::tree_hit || event.kind == shot_event_kind::leaves ? 1 : 0;
            }
        }
        // And hit low straight at the hole's nearest tree.
        refresh_static_anchor_cache(game);
        const glm::vec3 from = game.ball->position;
        const auto nearest = std::min_element(game.static_anchors.trees.begin(), game.static_anchors.trees.end(),
                                              [&from](const tree_body& a, const tree_body& b) {
                                                  return horizontal_distance(a.base, from) < horizontal_distance(b.base, from);
                                              });
        REQUIRE(nearest != game.static_anchors.trees.end());
        shot_setup roll;
        roll.ball_start = from;
        roll.aim_angle = wrap_angle(yaw_towards(from, nearest->base));
        roll.club_id = "driver";
        roll = stocked(roll, game, 0.3f);
        roll.shot_at = shot_at;
        const shot_result rolled = simulate_shot(roll, server, content.tuning, content.clubs);
        CHECK(same_shot(simulate_shot(roll, client, game.tuning, game.clubs), rolled));
        for (const shot_event& event : rolled.events) {
            tree_hits += event.kind == shot_event_kind::tree_hit || event.kind == shot_event_kind::leaves ? 1 : 0;
        }
    }
    // The shots go through the trees, not only over open ground.
    CHECK(tree_hits > 0);
}

// Opening and booking the tee book check a destination by its manifest alone, so the manifest
// must say what booking needs, exactly as the built course would.
TEST_CASE("a destination's manifest gives booking its carts and hole count, as the built course does; the hub is no destination") {
    const content_fixture fixture = fixture_content_files();
    const server_content content = *parse_server_content(fixture.files).content;
    const course_definition* manifest = find_server_course(content, fixture_hub_course().id);
    REQUIRE(manifest != nullptr);
    const std::optional<server_course> built = build_server_course(fixture.files, content, fixture_hub_course().id);
    REQUIRE(built.has_value());
    CHECK(manifest->carts == built->course.carts);
    CHECK(manifest->holes.size() == built->holes.size());
    REQUIRE(content.hub.has_value());
    CHECK(find_server_course(content, content.hub->id) == nullptr);
}
