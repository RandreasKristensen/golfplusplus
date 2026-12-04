#include "game/reward_rules.h"

#include "game/json_util.h"

#include <algorithm>

namespace {
std::optional<xp_reward> xp_reward_from_json(const json& root, const char* key) {
    const json* object = json_object(root, key);
    const std::optional<std::string> skill = object != nullptr ? json_string(*object, "skill") : std::nullopt;
    const std::optional<int> xp = object != nullptr ? json_int(*object, "xp") : std::nullopt;
    if (!skill || skill->empty() || !xp || *xp <= 0) {
        return std::nullopt;
    }
    return xp_reward{*skill, *xp};
}

std::optional<shot_xp_reward> shot_reward_from_json(const json& root, const char* key) {
    const json* object = json_object(root, key);
    const json* skills = object != nullptr ? json_array(*object, "skills") : nullptr;
    const std::optional<int> xp = object != nullptr ? json_int(*object, "xp") : std::nullopt;
    if (skills == nullptr || skills->empty() || !xp || *xp <= 0) {
        return std::nullopt;
    }
    shot_xp_reward reward{{}, *xp};
    for (const json& skill : *skills) {
        if (!skill.is_string() || skill.get<std::string>().empty() ||
            std::find(reward.skill_ids.begin(), reward.skill_ids.end(), skill.get<std::string>()) != reward.skill_ids.end()) {
            return std::nullopt;
        }
        reward.skill_ids.push_back(skill.get<std::string>());
    }
    return reward;
}

std::optional<movement_xp_rate> movement_rate_from_json(const json& movement, const char* key) {
    const json* object = json_object(movement, key);
    const std::optional<std::string> skill = object != nullptr ? json_string(*object, "skill") : std::nullopt;
    const std::optional<float> meters = object != nullptr ? json_float(*object, "meters_per_xp") : std::nullopt;
    if (!skill || !meters || *meters <= 0.0f) {
        return std::nullopt;
    }
    return movement_xp_rate{*skill, *meters};
}
}

std::optional<reward_rules> parse_rewards_from_text(const std::string& text) {
    const std::optional<json> root = parse_json(text);
    const json* movement = root ? json_object(*root, "movement_xp") : nullptr;
    if (movement == nullptr) {
        return std::nullopt;
    }

    const std::optional<shot_xp_reward> shot = shot_reward_from_json(*root, "shot_xp");
    const std::optional<movement_xp_rate> walking = movement_rate_from_json(*movement, "walking");
    const std::optional<movement_xp_rate> cart = movement_rate_from_json(*movement, "cart_on_road");
    const auto dap = xp_reward_from_json(*root, "dap_xp");
    if (!shot || !walking || !cart || !dap) {
        return std::nullopt;
    }

    reward_rules rules;
    rules.dap = *dap;
    rules.shot = *shot;
    rules.walking = *walking;
    rules.cart_on_road = *cart;
    return rules;
}
