#include "game/game_content.h"

#include "game/content_files.h"
#include "game/course_loader.h"
#include "game/model_kinds.h"
#include "game/tuning_loader.h"

#include <filesystem>

game_content_load_result load_game_content(const std::string& asset_root) {
    game_content_load_result result;
    const std::filesystem::path root(asset_root);
    const auto fail = [&result, &root](const std::string& what) {
        result.error = what + " (asset root " + root.string() + ")";
        return result;
    };

    game_content content;
    content.asset_root = asset_root;

    const std::vector<std::string> tuning_texts = json_texts_in_directory(root / tuning_path);
    if (tuning_texts.empty()) {
        return fail(std::string("cannot read ") + tuning_path);
    }
    game_tuning_parse_result tuning = parse_game_tuning_from_texts(tuning_texts);
    if (!tuning.tuning) {
        return fail(tuning.error);
    }
    content.tuning = *tuning.tuning;
    for (const hub_model& wanted : hub_models()) {
        const auto source = read_text_file(root / "world/props" / (std::string(wanted.id) + ".json"));
        const auto model = source ? parse_prop_from_text(*source) : std::nullopt;
        if (!model || model->kind != wanted.kind) { return fail(std::string("cannot load hub prop ") + wanted.id); }
        content.hub_props.emplace(wanted.id, *model);
    }


    const std::optional<std::string> skills_text = read_text_file(root / skills_path);
    const std::optional<std::string> curves_text = read_text_file(root / curves_path);
    std::optional<skill_catalog> skills =
        skills_text && curves_text ? parse_skill_catalog_from_text(*skills_text, *curves_text) : std::nullopt;
    if (!skills) {
        return fail(std::string("cannot load ") + skills_path + " with " + curves_path);
    }
    content.skills = std::move(*skills);
    for (const std::filesystem::path& file : json_files_in_directory(root / pixel_icons_path)) {
        const std::optional<std::string> text = read_text_file(file);
        std::optional<pixel_icon> icon = text ? parse_pixel_icon_from_text(*text) : std::nullopt;
        if (!icon) {
            return fail("cannot load icon " + file.string());
        }
        content.icons.emplace(file.stem().string(), std::move(*icon));
    }
    for (const skill_definition& skill : content.skills.skills) {
        if (find_pixel_icon(content.icons, skill.icon) == nullptr) {
            return fail(skill.id + "'s icon " + skill.icon + " is not in " + pixel_icons_path);
        }
    }

    const std::optional<std::string> achievements_text = read_text_file(root / achievements_path);
    std::optional<achievement_catalog> achievements =
        achievements_text ? parse_achievement_catalog_from_text(*achievements_text) : std::nullopt;
    if (!achievements) {
        return fail(std::string("cannot load ") + achievements_path);
    }
    content.achievements = std::move(*achievements);

    const std::optional<std::string> rewards_text = read_text_file(root / rewards_path);
    const std::optional<reward_rules> rewards = rewards_text ? parse_rewards_from_text(*rewards_text) : std::nullopt;
    if (!rewards) {
        return fail(std::string("cannot load ") + rewards_path);
    }
    content.rewards = *rewards;

    item_catalog_load_result items = load_items(asset_root);
    if (!items.catalog) {
        return fail(items.error);
    }
    content.items = std::move(*items.catalog);
    effect_catalog_load_result effects = load_effects(asset_root);
    if (!effects.catalog) {
        return fail(effects.error);
    }
    content.effects = std::move(*effects.catalog);
    const std::optional<std::string> loadout_text = read_text_file(root / default_loadout_path);
    const std::optional<loadout> defaults = loadout_text ? parse_loadout_from_text(*loadout_text) : std::nullopt;
    if (!defaults || !loadout_fits(*defaults, content.items)) {
        return fail(std::string("cannot load ") + default_loadout_path);
    }
    content.default_loadout = *defaults;
    if (const std::string unlisted = unpayable_skill(content.skills, content.rewards, content.items); !unlisted.empty()) {
        return fail("XP paid into " + unlisted + ", which " + skills_path + " does not list as earned");
    }

    const std::optional<std::string> settings_text = read_text_file(root / setting_definitions_path);
    std::optional<std::vector<setting_definition>> settings =
        settings_text ? parse_setting_definitions_from_text(*settings_text) : std::nullopt;
    if (!settings || !has_applied_settings(*settings)) {
        return fail(std::string("cannot load ") + setting_definitions_path);
    }
    content.settings = std::move(*settings);

    content.clubs = clubs_of(content.items);
    if (content.clubs.empty()) {
        return fail(std::string("no clubs in ") + items_path);
    }
    const auto hub = load_hub(asset_root);
    if (!hub) { return fail(std::string("cannot load ") + hub_manifest_path); }
    content.hub = *hub;
    parsed<std::vector<course_definition>> courses = load_courses(asset_root);
    if (!courses.value) {
        return fail(courses.error);
    }
    content.courses = std::move(*courses.value);

    const std::optional<std::uint64_t> hash = load_simulation_content_hash(asset_root);
    if (!hash) {
        return fail("cannot fingerprint simulation content");
    }
    content.content_hash = *hash;
    result.content = std::move(content);
    return result;
}
