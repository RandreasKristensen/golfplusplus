#pragma once

// Why a ball is in play. Practice balls have no hole; warmup and scored balls do.
#include <cstdint>
#include <optional>

enum class ball_kind : std::uint8_t { scored, warmup, practice };

// The kind a coded number (a server row, a reducer argument) names, or nullopt.
inline std::optional<ball_kind> ball_kind_from_index(const int index) {
    return index >= 0 && index <= static_cast<int>(ball_kind::practice) ? std::optional<ball_kind>(static_cast<ball_kind>(index))
                                                                        : std::nullopt;
}
