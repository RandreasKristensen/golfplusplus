#include "doctest.h"

#include "game/server_errors.h"
#include "play_rules.h"
#include "progress_rollup.h"
#include "server_test_support.h"
#include "test_support.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace {
constexpr std::int64_t micros_per_day = 86400LL * 1000000LL;

// Midnight UTC starting a day, days since the epoch.
std::int64_t day(const std::int64_t days) {
    return days * micros_per_day;
}
}

TEST_CASE("an award's month is its UTC calendar month, either side of every boundary") {
    CHECK(award_month(0) == 197001);
    CHECK(award_month(day(31) - 1) == 197001);
    CHECK(award_month(day(31)) == 197002);
    // 2024 is a leap year: 29 February, then 1 March (days 19782 and 19783).
    CHECK(award_month(day(19782)) == 202402);
    CHECK(award_month(day(19783) - 1) == 202402);
    CHECK(award_month(day(19783)) == 202403);
    // New Year 2026 (day 20454), and 31 December 2025 just before.
    CHECK(award_month(day(20454) - 1) == 202512);
    CHECK(award_month(day(20454)) == 202601);
    // 2000 is a leap year, 2100 is not.
    CHECK(award_month(day(11016)) == 200002);  // 29 February 2000
    CHECK(award_month(day(47541)) == 210003);  // 1 March 2100, the day after 28 February
    CHECK(award_month(day(47540)) == 210002);
    CHECK(award_month(-1) == 196912);
}

TEST_CASE("the shipped keeps are positive and a rollup runs within the shortest") {
    const server_tuning& server = shipped_content().tuning.server;
    CHECK(server.xp_award_keep_hours.shortest() > 0.0f);
    CHECK(server.xp_rollup_interval_hours > 0.0f);
    CHECK(server.xp_rollup_interval_hours <= server.xp_award_keep_hours.shortest());
    CHECK(server.xp_rollup_batch_awards > 0);
}

namespace {
constexpr std::int64_t micros_per_hour = 3600LL * 1000000LL;

rolled_award award_of(const std::uint64_t id, const std::uint64_t golfer, const std::string& skill, const std::int64_t amount,
                      const std::int64_t at, const std::string& source) {
    return rolled_award{golfer, skill, amount, at, id, source};
}

std::int64_t total_of(const std::vector<rolled_award>& awards, const std::uint64_t golfer, const std::string& skill) {
    std::int64_t total = 0;
    for (const rolled_award& award : awards) {
        total += award.golfer_id == golfer && award.skill_id == skill ? award.amount : 0;
    }
    return total;
}

// Every source with its own keep, hours.
xp_award_keeps mixed_keeps() {
    xp_award_keeps keeps;
    keeps.shot = 4.0f;
    keeps.movement = 1.0f;
    keeps.item = 2.0f;
    keeps.collectible = 3.0f;
    keeps.dap = 0.5f;
    return keeps;
}
}

TEST_CASE("an award past its source's keep is due and one inside it is not") {
    const std::int64_t now = day(20454) + 12345;
    const xp_award_keeps keeps = mixed_keeps();
    CHECK(shortest_keep_micros(keeps) == micros_per_hour / 2);
    const std::vector<std::pair<const char*, float>> sources{{award_source_shot, 4.0f}, {award_source_movement, 1.0f},
                                                             {award_source_item, 2.0f}, {award_source_collectible, 3.0f},
                                                             {award_source_dap, 0.5f}};
    for (const auto& [source, hours] : sources) {
        const auto keep = static_cast<std::int64_t>(static_cast<double>(hours) * static_cast<double>(micros_per_hour));
        due_awards due(now, keeps, 10);
        due.offer(award_of(1, 1, "putting", 5, now - keep + 1, source));  // a moment inside
        due.offer(award_of(2, 1, "putting", 5, now - keep, source));      // exactly the keep
        due.offer(award_of(3, 1, "putting", 5, now - keep - 1, source));  // a moment past
        REQUIRE(due.taken().size() == 1U);
        CHECK(due.taken().front().id == 3U);
    }
    // Different keeps: a dap of 40 minutes is due, a shot as old is not.
    due_awards mixed(now, keeps, 10);
    mixed.offer(award_of(1, 1, "putting", 5, now - 40 * micros_per_hour / 60, award_source_shot));
    mixed.offer(award_of(2, 1, "social", 5, now - 40 * micros_per_hour / 60, award_source_dap));
    REQUIRE(mixed.taken().size() == 1U);
    CHECK(mixed.taken().front().id == 2U);
    // A source with no keep is never folded.
    due_awards unknown(now, keeps, 10);
    unknown.offer(award_of(1, 1, "putting", 5, now - 1000 * micros_per_hour, "unheard_of"));
    CHECK(unknown.taken().empty());
}

TEST_CASE("rolling up due awards keeps every golfer's and skill's total") {
    const std::int64_t now = day(20454) + 12345;
    const std::vector<rolled_award> ledger{
        award_of(1, 1, "putting", 10, now - 10 * micros_per_hour, award_source_shot),
        award_of(2, 1, "putting", -3, now - 9 * micros_per_hour, award_source_movement),
        award_of(3, 1, "driving", 2, now - 5 * micros_per_hour, award_source_dap),
        award_of(4, 2, "putting", 7, now - 3 * micros_per_hour, award_source_item),
        award_of(5, 1, "putting", 4, now - 90 * 60 * 1000000LL, award_source_movement),
        award_of(6, 1, "putting", 8, now - 60 * 1000000LL, award_source_movement),  // inside every keep
    };
    due_awards due(now, mixed_keeps(), 100);
    for (const rolled_award& award : ledger) {
        due.offer(award);
    }
    REQUIRE(due.taken().size() == 5U);
    std::vector<rolled_award> remaining;
    for (const rolled_award& award : ledger) {
        const bool folded = std::any_of(due.taken().begin(), due.taken().end(),
                                        [&](const rolled_award& taken) { return taken.id == award.id; });
        if (!folded) {
            remaining.push_back(award);
        }
    }
    REQUIRE(remaining.size() == 1U);
    const std::vector<rollup_sum> sums = rolled_up(due.taken());
    for (const auto& [golfer, skill] : std::vector<std::pair<std::uint64_t, std::string>>{{1, "putting"}, {1, "driving"}, {2, "putting"}}) {
        std::int64_t rolled = 0;
        for (const rollup_sum& sum : sums) {
            rolled += sum.golfer_id == golfer && sum.skill_id == skill ? sum.amount : 0;
        }
        CHECK(total_of(ledger, golfer, skill) == total_of(remaining, golfer, skill) + rolled);
    }
}

TEST_CASE("a run takes at most its batch, oldest first, and the rest wait for the next run") {
    const std::int64_t now = day(20454);
    std::vector<rolled_award> ledger;  // oldest first
    for (std::uint64_t id = 1; id <= 7; ++id) {
        ledger.push_back(award_of(id, 1, "putting", 1, now - (20 - static_cast<std::int64_t>(id)) * micros_per_hour, award_source_movement));
    }
    due_awards first(now, mixed_keeps(), 3);
    for (const rolled_award& award : ledger) {
        first.offer(award);
    }
    REQUIRE(first.taken().size() == 3U);
    CHECK(first.full());
    CHECK(first.taken()[0].id == 1U);
    CHECK(first.taken()[1].id == 2U);
    CHECK(first.taken()[2].id == 3U);
    ledger.erase(ledger.begin(), ledger.begin() + 3);
    due_awards second(now, mixed_keeps(), 3);
    for (const rolled_award& award : ledger) {
        second.offer(award);
    }
    REQUIRE(second.taken().size() == 3U);
    CHECK(second.taken().front().id == 4U);
    CHECK(second.taken().back().id == 6U);
}

TEST_CASE("awards not yet due ahead of due ones don't use up the batch") {
    const std::int64_t now = day(20454);
    const std::vector<rolled_award> ledger{
        award_of(1, 1, "putting", 1, now - 3 * micros_per_hour, award_source_shot),  // inside the shot keep
        award_of(2, 1, "putting", 1, now - 2 * micros_per_hour, award_source_movement),
        award_of(3, 1, "putting", 1, now - 2 * micros_per_hour, award_source_movement),
        award_of(4, 1, "putting", 1, now - 2 * micros_per_hour, award_source_movement),
    };
    due_awards due(now, mixed_keeps(), 2);
    for (const rolled_award& award : ledger) {
        due.offer(award);
    }
    REQUIRE(due.taken().size() == 2U);
    CHECK(due.taken()[0].id == 2U);
    CHECK(due.taken()[1].id == 3U);
}

TEST_CASE("an item use replayed after its award is folded pays nothing") {
    const server_content content = fixture_server_content();
    const loadout& equipped = content.default_loadout;
    const item_definition& cigarette = *content.items.find(equipped.smokable);
    const std::int64_t use_ms = static_cast<std::int64_t>(cigarette.use->seconds_per_use * 1000.0f);
    const std::int64_t used_at = 1000000;
    // The award ledger holds none of it any more, but the use row keeps when
    // it started: a request inside the use is refused, not paid.
    CHECK(check_item_use(equipped.smokable, equipped, used_at, used_at + use_ms / 2, content) == error_too_soon);
    // A later request is a new use with its own key, never the folded one.
    CHECK(item_award_key(1, equipped.smokable, used_at + use_ms) != item_award_key(1, equipped.smokable, used_at));
    CHECK(item_award_key(1, equipped.smokable, used_at) != item_award_key(2, equipped.smokable, used_at));
}

TEST_CASE("rolled up awards sum per golfer, skill and month, keeping every point") {
    const std::int64_t january = day(20454);       // 1 January 2026
    const std::int64_t february = day(20454 + 31);  // 1 February 2026
    const std::vector<rolled_award> awards{
        award_of(1, 1, "putting", 10, january, award_source_shot),
        award_of(2, 1, "putting", -3, january + day(5), award_source_shot),  // a correction
        award_of(3, 1, "putting", 7, february - 1, award_source_shot),
        award_of(4, 1, "putting", 4, february, award_source_shot),
        award_of(5, 1, "driving", 2, january, award_source_shot),
        award_of(6, 2, "putting", 5, january, award_source_shot),
    };
    const std::vector<rollup_sum> sums = rolled_up(awards);
    REQUIRE(sums.size() == 4U);
    CHECK(sums[0].golfer_id == 1U);
    CHECK(sums[0].skill_id == "driving");
    CHECK(sums[0].month == 202601);
    CHECK(sums[0].amount == 2);
    CHECK(sums[1].skill_id == "putting");
    CHECK(sums[1].month == 202601);
    CHECK(sums[1].amount == 14);
    CHECK(sums[2].skill_id == "putting");
    CHECK(sums[2].month == 202602);
    CHECK(sums[2].amount == 4);
    CHECK(sums[3].golfer_id == 2U);
    CHECK(sums[3].amount == 5);
    std::int64_t awarded = 0;
    for (const rolled_award& award : awards) {
        awarded += award.amount;
    }
    std::int64_t summed = 0;
    for (const rollup_sum& sum : sums) {
        summed += sum.amount;
    }
    CHECK(summed == awarded);
    CHECK(rollup_key(1, "putting", 202601) == "1:putting:202601");
    CHECK(rollup_key(1, "putting", 202601) != rollup_key(11, "putting", 202601));
    CHECK(rolled_up({}).empty());
}
