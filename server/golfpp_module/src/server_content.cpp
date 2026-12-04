#include "server_content.h"

#include "game/course_loader.h"
#include "game/hub_scene.h"
#include "game/json_util.h"
#include "game/model_kinds.h"
#include "game/settings.h"
#include "game/course_world_loader.h"
#include "game/hole_loader.h"
#include "game/text_assets.h"
#include "game/tuning_loader.h"
#include "game/weather.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <utility>

namespace {
std::optional<std::string> file_text(const content_files& files, const std::string& path) {
    const auto found = files.find(path);
    return found != files.end() ? std::optional<std::string>(std::string(found->second)) : std::nullopt;
}

// Every file directly in `directory` (tuning_path), in path order.
std::vector<std::string> files_in(const content_files& files, const std::string& directory) {
    std::vector<std::string> texts;
    const std::string prefix = directory + "/";
    for (const auto& [path, text] : files) {
        if (path.compare(0, prefix.size(), prefix) == 0 && path.find('/', prefix.size()) == std::string::npos) {
            texts.emplace_back(text);
        }
    }
    return texts;
}

// The favourite_colour setting's max in the settings file's text.
std::optional<int> favourite_colour_max_of(const std::string& text) {
    const std::optional<json> root = parse_json(text);
    const json* settings = root ? json_array(*root, "settings") : nullptr;
    if (settings == nullptr) {
        return std::nullopt;
    }
    for (const json& setting : *settings) {
        if (json_string(setting, "id") == std::string(setting_favourite_colour)) {
            const std::optional<int> max = json_int(setting, "max");
            return max && *max > 0 ? max : std::nullopt;
        }
    }
    return std::nullopt;
}
}

server_content_load_result parse_server_content(const content_files& files) {
    server_content_load_result result;
    server_content content;
    content.content_hash = simulation_content_hash(files);
    for (const hub_model& wanted : hub_models()) {
        const auto source = file_text(files, std::string("world/props/") + wanted.id + ".json");
        const auto model = source ? parse_prop_from_text(*source) : std::nullopt;
        if (!model || model->kind != wanted.kind) { result.error = std::string("cannot load hub prop ") + wanted.id; return result; }
        content.hub_props.emplace(wanted.id, *model);
    }

    const std::vector<std::string> tuning_texts = files_in(files, tuning_path);
    if (tuning_texts.empty()) {
        result.error = std::string("missing ") + tuning_path;
        return result;
    }
    const game_tuning_parse_result tuning = parse_game_tuning_from_texts(tuning_texts);
    if (!tuning.tuning) {
        result.error = tuning.error;
        return result;
    }
    content.tuning = *tuning.tuning;

    const std::optional<std::string> rewards_text = file_text(files, rewards_path);
    const std::optional<reward_rules> rewards = rewards_text ? parse_rewards_from_text(*rewards_text) : std::nullopt;
    if (!rewards) {
        result.error = std::string("cannot load ") + rewards_path;
        return result;
    }
    content.rewards = *rewards;

    std::map<std::string, std::string> item_texts;
    const std::string items_prefix = std::string(items_path) + "/";
    for (const auto& [path, text] : files) {
        if (path.compare(0, items_prefix.size(), items_prefix) == 0 && path.find('/', items_prefix.size()) != std::string::npos) {
            item_texts[path.substr(items_prefix.size())] = std::string(text);
        }
    }
    item_catalog_load_result items = parse_item_catalog(item_texts);
    if (!items.catalog) {
        result.error = items.error;
        return result;
    }
    content.items = std::move(*items.catalog);
    std::map<std::string, std::string> effect_texts;
    const std::string effects_prefix = std::string(effects_path) + "/";
    for (const auto& [path, text] : files) {
        if (path.compare(0, effects_prefix.size(), effects_prefix) == 0) {
            effect_texts[path.substr(effects_prefix.size())] = std::string(text);
        }
    }
    effect_catalog_load_result effects = parse_effect_catalog(effect_texts);
    if (!effects.catalog) {
        result.error = effects.error;
        return result;
    }
    content.effects = std::move(*effects.catalog);
    const std::optional<std::string> loadout_text = file_text(files, default_loadout_path);
    const std::optional<loadout> defaults = loadout_text ? parse_loadout_from_text(*loadout_text) : std::nullopt;
    if (!defaults || !loadout_fits(*defaults, content.items)) {
        result.error = std::string("cannot load ") + default_loadout_path;
        return result;
    }
    content.default_loadout = *defaults;

    const std::optional<std::string> skills_text = file_text(files, skills_path);
    const std::optional<std::string> curves_text = file_text(files, curves_path);
    std::optional<skill_catalog> skills =
        skills_text && curves_text ? parse_skill_catalog_from_text(*skills_text, *curves_text) : std::nullopt;
    if (!skills) {
        result.error = std::string("cannot load ") + skills_path + " with " + curves_path;
        return result;
    }
    content.skills = std::move(*skills);
    const std::optional<std::string> achievements_text = file_text(files, achievements_path);
    std::optional<achievement_catalog> achievements =
        achievements_text ? parse_achievement_catalog_from_text(*achievements_text) : std::nullopt;
    if (!achievements) {
        result.error = std::string("cannot load ") + achievements_path;
        return result;
    }
    content.achievements = std::move(*achievements);
    if (const std::string unlisted = unpayable_skill(content.skills, content.rewards, content.items); !unlisted.empty()) {
        result.error = "XP paid into " + unlisted + ", which " + skills_path + " does not list as earned";
        return result;
    }
    content.clubs = clubs_of(content.items);
    if (content.clubs.empty()) {
        result.error = std::string("no clubs in ") + items_path;
        return result;
    }

    const std::optional<std::string> font_text = file_text(files, text_font_path);
    const std::optional<pixel_font_data> font = font_text ? parse_pixel_font(*font_text) : std::nullopt;
    if (!font) {
        result.error = std::string("cannot load ") + text_font_path;
        return result;
    }
    content.font = *font;

    const std::optional<std::string> settings_text = file_text(files, setting_definitions_path);
    const std::optional<int> colour_max = settings_text ? favourite_colour_max_of(*settings_text) : std::nullopt;
    if (!colour_max) {
        result.error = std::string("cannot load ") + setting_favourite_colour + " from " + setting_definitions_path;
        return result;
    }
    content.favourite_colour_max = *colour_max;


    std::map<std::string, std::string> manifests;
    for (const auto& [path, text] : files) {
        if (course_folder_of(path)) {
            manifests.emplace(path, std::string(text));
        }
    }
    parsed<std::vector<course_definition>> courses = parse_courses(manifests);
    if (!courses.value) {
        result.error = courses.error;
        return result;
    }
    content.courses = std::move(*courses.value);

    const auto hub_text = file_text(files, hub_manifest_path);
    content.hub = hub_text ? parse_hub_from_text(*hub_text) : std::nullopt;
    if (!content.hub) { result.error = "cannot load hub"; return result; }
    result.content = std::move(content);
    return result;
}

shot_course server_shot_course(const server_course& course, const std::size_t hole, const std::int64_t shot_at,
                               const std::vector<int>& flags_out, const server_content& content) {
    const game_tuning& tuning = content.tuning;
    std::vector<bool> flags_in(course.area.cups.size(), true);
    for (const int out : flags_out) {
        if (out >= 0 && static_cast<std::size_t>(out) < flags_in.size()) {
            flags_in[static_cast<std::size_t>(out)] = false;
        }
    }
    auto made = make_shot_course(course.area, hole, weather_at(tuning.weather, tuning.wind, tuning.sky_clock, course.course, shot_at),
                            course.course, flags_in, tuning);
    made.practice = !course.course.rules.scored;
    return made;
}

const course_definition* find_server_course(const server_content& content, const std::string& course_id) {
    const auto found = std::find_if(content.courses.begin(), content.courses.end(),
                                    [&course_id](const course_definition& course) { return course.id == course_id; });
    return found != content.courses.end() ? &*found : nullptr;
}

std::optional<server_course> build_server_course(const content_files& files,
                                                 const server_content& content,
                                                 const std::string& course_id) {
    if (content.hub && content.hub->id == course_id) {
        const auto text = file_text(files, content.hub->world);
        auto world = text ? parse_world_from_text(*text).value : std::nullopt;
        if (!world) { return std::nullopt; }
        world->hub = content.hub->anchors;
        server_course built;
        built.kind = place_kind::hub; built.hub = content.hub; built.course = *content.hub;
        built.world = *world;
        built.area = build_hub_area(*content.hub, *world, content.tuning, bus_ground_pad(*world, content.hub_props));
        place_hub_scene(built.area, *world, content.hub_props, content.tuning);
        return built;
    }
    const course_definition* course = find_server_course(content, course_id);
    if (course == nullptr) {
        return std::nullopt;
    }

    std::vector<hole_data> holes;
    for (std::size_t i = 0; i < course->holes.size(); ++i) {
        const std::optional<std::string> text = file_text(files, course_hole_reference(*course, i));
        std::optional<hole_data> hole = text ? parse_hole_from_text(*text).value : std::nullopt;
        if (!hole) {
            return std::nullopt;
        }
        holes.push_back(std::move(*hole));
    }
    const std::optional<std::string> world_text = file_text(files, course->world);
    std::optional<course_world_definition> world =
        world_text ? parse_course_world_from_text(*world_text, *course).value : std::nullopt;
    if (!world || holes.empty()) {
        return std::nullopt;
    }

    server_course built;
    built.course = *course;
    built.area = build_course_area(holes, *world, content.tuning, bus_ground_pad(*world, content.hub_props));
    place_hub_scene(built.area, *world, content.hub_props, content.tuning);
    for (std::size_t i = 0; i < holes.size(); ++i) {
        hole_data placed = place_hole(holes[i], world->hole_starts[i]);
        built.holes.push_back(std::move(placed));
    }
    built.world = std::move(*world);
    return built;
}
