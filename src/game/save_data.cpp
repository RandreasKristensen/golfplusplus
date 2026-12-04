#include "game/save_data.h"

#include "game/json_util.h"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace {
// nullopt when an entry is not an integer in 0..INT64_MAX: such a save is
// refused (and backed up by load_save), never wrapped or clamped to zero.
std::optional<skill_progression> skills_from_json(const json& root) {
    skill_progression progression;
    if (const json* skills = json_object(root, "skills")) {
        for (auto it = skills->begin(); it != skills->end(); ++it) {
            const json& value = it.value();
            if (!value.is_number_integer()) {
                return std::nullopt;
            }
            if (value.is_number_unsigned()) {
                if (value.get<std::uint64_t>() > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
                    return std::nullopt;
                }
            } else if (value.get<std::int64_t>() < 0) {
                return std::nullopt;
            }
            progression[it.key()].xp = value.get<std::int64_t>();
        }
    }
    return progression;
}

std::map<std::string, repeatable_collectible_state> repeatable_collectibles_from_json(const json& root) {
    std::map<std::string, repeatable_collectible_state> values;
    if (const json* collectibles = json_object(root, "repeatable_collectibles")) {
        for (auto it = collectibles->begin(); it != collectibles->end(); ++it) {
            repeatable_collectible_state state;
            state.claim_count = std::max(0, json_int(it.value(), "claim_count").value_or(0));
            state.claimed_at_holes_completed = json_int(it.value(), "claimed_at_holes_completed");
            values[it.key()] = state;
        }
    }
    return values;
}

std::optional<fallen_body> body_from_json(const json& entry) {
    const std::optional<std::string> place = json_string(entry, "place");
    const std::optional<glm::vec3> position = json_vec3(entry, "position");
    const std::optional<float> yaw = json_float(entry, "yaw");
    const auto fell = entry.find("fell_at_ms");
    const auto expires = entry.find("expires_at_ms");
    const std::optional<bool> bag = json_bool(entry, "bag_on_back");
    const std::optional<int> colour = json_int(entry, "colour");
    const std::optional<std::string> hand = json_string(entry, "hand");
    if (!place || !position || !yaw || fell == entry.end() || expires == entry.end() || !bag || !colour || *colour < 0 ||
        *colour > 255 || !hand || (*hand != "left" && *hand != "right")) {
        return std::nullopt;
    }
    const std::optional<std::int64_t> fell_at = json_int64(*fell);
    const std::optional<std::int64_t> expires_at = json_int64(*expires);
    if (!fell_at || !expires_at) {
        return std::nullopt;
    }
    fallen_body body;
    body.place_id = *place;
    body.position = *position;
    body.yaw = *yaw;
    body.fell_at_ms = *fell_at;
    body.expires_at_ms = *expires_at;
    body.bag_on_back = *bag;
    body.colour = static_cast<std::uint8_t>(*colour);
    body.hand = *hand == "left" ? handedness::left : handedness::right;
    return body;
}

// Counts are whole numbers, never negative; one that is not is dropped.
golfer_statistics statistics_from_json(const json& root) {
    golfer_statistics stats;
    const json* entry = json_object(root, "statistics");
    if (entry == nullptr) {
        return stats;
    }
    if (const json* totals = json_object(*entry, "totals")) {
        for (auto it = totals->begin(); it != totals->end(); ++it) {
            const std::optional<std::int64_t> value = json_int64(it.value());
            if (value && *value >= 0) {
                stats.totals[it.key()] = *value;
            }
        }
    }
    if (const json* courses = json_object(*entry, "courses")) {
        for (auto it = courses->begin(); it != courses->end(); ++it) {
            course_record record;
            record.holes_played = std::max(0, json_int(it.value(), "holes_played").value_or(0));
            record.rounds_completed = std::max(0, json_int(it.value(), "rounds_completed").value_or(0));
            record.best_round = json_int(it.value(), "best_round");
            record.best_round_par = json_int(it.value(), "best_round_par").value_or(0);
            record.round_holes = json_int(it.value(), "round_holes").value_or(0);
            stats.courses[it.key()] = record;
        }
    }
    return stats;
}

json statistics_to_json(const golfer_statistics& stats) {
    json totals = json::object();
    for (const auto& [id, value] : stats.totals) {
        totals[id] = value;
    }
    json courses = json::object();
    for (const auto& [id, record] : stats.courses) {
        json value = json::object();
        value["holes_played"] = record.holes_played;
        value["rounds_completed"] = record.rounds_completed;
        if (record.best_round) {
            value["best_round"] = *record.best_round;
            value["best_round_par"] = record.best_round_par;
            value["round_holes"] = record.round_holes;
        }
        courses[id] = value;
    }
    json entry = json::object();
    entry["totals"] = totals;
    entry["courses"] = courses;
    return entry;
}

// The rounds that read whole; one that does not is dropped.
std::vector<played_round> rounds_from_json(const json& root) {
    std::vector<played_round> rounds;
    if (const json* entries = json_array(root, "rounds")) {
        for (const json& entry : *entries) {
            const std::optional<std::string> course = entry.is_object() ? json_string(entry, "course") : std::nullopt;
            const json* strokes = entry.is_object() ? json_array(entry, "strokes") : nullptr;
            if (!course || strokes == nullptr) {
                continue;
            }
            played_round round{*course, {}};
            for (const json& value : *strokes) {
                round.strokes.push_back(std::max(0, json_int(value).value_or(0)));
            }
            rounds.push_back(std::move(round));
        }
    }
    return rounds;
}

// The bodies that read whole; one that does not is dropped, not the save.
std::vector<fallen_body> bodies_from_json(const json& root) {
    std::vector<fallen_body> bodies;
    if (const json* entries = json_array(root, "bodies")) {
        for (const json& entry : *entries) {
            if (std::optional<fallen_body> body = entry.is_object() ? body_from_json(entry) : std::nullopt) {
                bodies.push_back(std::move(*body));
            }
        }
    }
    return bodies;
}
}

save_data migrate_save_data(save_data save) {
    // v1-v4: fields since removed (money, unlocks, quests, current course and
    // hole, hole scores). Parsing ignores them, so nothing to convert.
    if (save.version < 6) {
        // v6 counts completed holes for cooldowns; old claim positions were
        // per-round hole indices and are dropped.
        save.holes_completed = 0;
        for (auto& [id, state] : save.repeatable_collectibles) {
            state.claimed_at_holes_completed.reset();
        }
    }
    save.version = current_save_version;
    return save;
}

std::optional<save_data> parse_save_data(const std::string& text) {
    const std::optional<json> root = parse_json(text);
    if (!root || !root->is_object()) {
        return std::nullopt;
    }

    save_data save;
    save.version = json_int(*root, "version").value_or(0);
    if (save.version > current_save_version) {
        return std::nullopt;
    }
    save.completed_course_ids = json_string_array(*root, "completed_course_ids");
    save.holes_completed = std::max(0, json_int(*root, "holes_completed").value_or(0));
    const std::optional<skill_progression> skills = skills_from_json(*root);
    if (!skills) {
        return std::nullopt;
    }
    save.skills = *skills;
    save.collected_ids = json_string_array(*root, "collected_ids");
    save.repeatable_collectibles = repeatable_collectibles_from_json(*root);
    save.world_flags = json_string_array(*root, "world_flags");
    if (const std::optional<std::string> natural = json_string(*root, "natural_shape")) {
        save.natural = natural_shape_from_name(*natural);
    }
    save.bodies = bodies_from_json(*root);
    save.statistics = statistics_from_json(*root);
    save.achievements = json_string_array(*root, "achievements");
    save.title = json_string(*root, "title").value_or("");
    save.rounds = rounds_from_json(*root);
    if (const json* equipped = json_object(*root, "loadout")) {
        save.equipped = parse_loadout_from_text(equipped->dump()).value_or(loadout{});
    }
    return migrate_save_data(save);
}

std::string save_data_to_json(const save_data& save) {
    json root = json::object();
    root["version"] = current_save_version;
    root["completed_course_ids"] = save.completed_course_ids;
    root["holes_completed"] = save.holes_completed;
    root["collected_ids"] = save.collected_ids;
    root["world_flags"] = save.world_flags;

    json skills = json::object();
    for (const auto& [id, progress] : save.skills) {
        skills[id] = progress.xp;
    }
    root["skills"] = skills;

    json repeatable = json::object();
    for (const auto& [id, state] : save.repeatable_collectibles) {
        json value = json::object();
        value["claim_count"] = state.claim_count;
        if (state.claimed_at_holes_completed) {
            value["claimed_at_holes_completed"] = *state.claimed_at_holes_completed;
        }
        repeatable[id] = value;
    }
    root["repeatable_collectibles"] = repeatable;

    json equipped = json::object();
    equipped["cart"] = save.equipped.cart;
    equipped["cart_mounts"] = save.equipped.cart_mounts;
    equipped["smokable"] = save.equipped.smokable;
    equipped["drinkable"] = save.equipped.drinkable;
    equipped["bag"] = save.equipped.bag;
    root["loadout"] = equipped;
    if (save.natural) {
        root["natural_shape"] = natural_shape_name(*save.natural);
    }

    json bodies = json::array();
    for (const fallen_body& body : save.bodies) {
        json entry = json::object();
        entry["place"] = body.place_id;
        entry["position"] = {body.position.x, body.position.y, body.position.z};
        entry["yaw"] = body.yaw;
        entry["fell_at_ms"] = body.fell_at_ms;
        entry["expires_at_ms"] = body.expires_at_ms;
        entry["bag_on_back"] = body.bag_on_back;
        entry["colour"] = static_cast<int>(body.colour);
        entry["hand"] = body.hand == handedness::left ? "left" : "right";
        bodies.push_back(entry);
    }
    root["bodies"] = bodies;
    root["statistics"] = statistics_to_json(save.statistics);
    root["achievements"] = save.achievements;
    if (!save.title.empty()) {
        root["title"] = save.title;
    }
    json rounds = json::array();
    for (const played_round& round : save.rounds) {
        rounds.push_back(json{{"course", round.course_id}, {"strokes", round.strokes}});
    }
    root["rounds"] = rounds;

    return root.dump(2) + "\n";
}
