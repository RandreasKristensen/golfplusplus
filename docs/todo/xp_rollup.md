# Roll high-rate XP awards up sooner

Every XP payment online is an `xp_award` row (`server/golfpp_module/src/lib.cpp`,
`pay_award`), kept `server.xp_award_keep_days` (90, `network.json`) so its
`dedupe_key` stops the same event paying twice, then summed into monthly
`xp_rollup` rows by `roll_up_xp` (`progress_rollup.h`). Read
[networking rules](../networking_rules.md) ("Progress lasts") and
[gameplay rules](../gameplay_rules.md) first.

## Orchestration

One Opus orchestrator owns this file, gives the parts to a Sonnet implementer
(one writer at a time; a read-only reviewer alongside), reviews every diff
against AGENTS.md and runs the checks. When built, record the outcome in the
networking rules and delete this file.

## Why

A cigarette pays every 2 s (`assets/play/items/smokable/cigarette.json`) and
a dap every 1.4 s, uncapped by design. One account doing either all day
writes tens of thousands of rows, kept 90 days: Maincloud bills the storage
and every account multiplies it. Shots and collectibles are rare and need the
long keep; high-rate sources do not, because their keys can never come again
after a short time.

## 1. How long each source is kept

Find, per `award_source_*` (shot, movement, item, collectible, dap), how long
its dedupe key can still be asked for again: what in the key ties it to a
moment (a use's start, a pair id, a motion's steps) and the longest a retried
request can arrive late (`contact_rewind_seconds`, reconnects). Report that
before changing anything. Then a keep per source in `network.json`
(`xp_award_keep_days` becomes a per-source table; hours where days are too
coarse), each the shortest that still keeps a key until its event can no
longer repeat, with the reason beside it in the networking rules.

## 2. Rolling up on time

`roll_up_xp` folds each source at its own cutoff, often enough for the
shortest keep (`xp_rollup_interval_hours`), within one reducer's budget (a
bounded batch per run, the rest next run). Totals never change: a skill's XP
is still its awards plus its rollups.
**Tests:** native rollup tests that a source past its keep is folded and one
inside it is not; totals equal before and after; a replay of an item use
after its fold still pays nothing (its one-use proof, such as the use row, is
kept or checked another way: find which).

## Checks

The test triad from AGENTS.md; the online check against a fresh local
database, smoking for a while and watching the `xp_award` count fall after a
rollup.
