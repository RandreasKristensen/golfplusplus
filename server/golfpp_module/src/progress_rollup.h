#pragma once

// Old XP awards summed per golfer, skill and calendar month (UTC), so the
// award ledger keeps per-award detail only as long as its source's keep
// (server.xp_award_keep_hours): a key stays until its event can no longer be
// asked for again. The sums keep every point: a golfer's skill XP is its
// awards plus its rollups. Run by the module's scheduled roll_up_xp, a bounded
// batch at a time. Pure.

#include "game/game_tuning.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// What earned an award (xp_award_row::source).
constexpr const char* award_source_shot = "shot";
constexpr const char* award_source_movement = "movement";
constexpr const char* award_source_item = "item";
constexpr const char* award_source_collectible = "collectible";
constexpr const char* award_source_dap = "dap";

struct rolled_award {
    std::uint64_t golfer_id = 0;
    std::string skill_id;
    std::int64_t amount = 0;
    std::int64_t at_micros = 0;  // since the Unix epoch
    std::uint64_t id = 0;        // its ledger row
    std::string source;          // award_source_*
};

struct rollup_sum {
    std::uint64_t golfer_id = 0;
    std::string skill_id;
    std::int32_t month = 0;  // award_month
    std::int64_t amount = 0;
};

// The UTC calendar month `micros` since the Unix epoch falls in, as yyyymm.
std::int32_t award_month(std::int64_t micros);

// The unique key of a golfer's rollup of a skill in a month.
std::string rollup_key(std::uint64_t golfer_id, const std::string& skill_id, std::int32_t month);

// `hours` as whole microseconds, the one conversion for keeps and the run interval.
std::int64_t hours_to_micros(float hours);

// The shortest keep, in microseconds: awards newer than this are never due.
std::int64_t shortest_keep_micros(const xp_award_keeps& keeps);

// The awards past their own source's keep, taken oldest first up to a batch.
// An award of a source with no keep is never due.
class due_awards {
public:
    due_awards(std::int64_t now_micros, const xp_award_keeps& keeps, std::size_t batch);

    // Takes `award` (offered oldest first) if it is due and the batch has room.
    void offer(const rolled_award& award);
    bool full() const { return taken_.size() >= batch_; }
    const std::vector<rolled_award>& taken() const { return taken_; }

private:
    std::int64_t now_micros_;
    xp_award_keeps keeps_;
    std::size_t batch_;
    std::vector<rolled_award> taken_;
};

// `awards` summed by golfer, skill and month, in that order.
std::vector<rollup_sum> rolled_up(const std::vector<rolled_award>& awards);
