# Strength: a simple first version

A temporary, deliberately simple Strength skill (owner, 2026-11-30). The full
plan, where Strength takes part in shot ability and the lone righting moves to
level 60, is section 13 of `docs/todo/skills.md`; this version is reworked into
that one later. Read [gameplay rules](../gameplay_rules.md) and
[networking rules](../networking_rules.md) first.

## Orchestration

One Opus orchestrator owns this file and gives each part to a Sonnet
implementer (one writer at a time in its tree; read-only reviewers alongside),
reviews every diff against AGENTS.md and runs the checks. Part 1 can start at
once; part 2 waits until `docs/todo/cart_fixes.md` part 2 (two-player
righting) is merged. When built, record the outcome in the gameplay rules,
update `docs/todo/skills.md` section 13 to say what exists, and delete this file.

## Running in parallel with other todos

Part 1 can run in its own worktree beside the others if the owner allows
worktrees for the run (AGENTS.md otherwise keeps every agent on `main` with no
branches). The owner creates and merges it; the orchestrator does not commit,
branch or merge.

- Owns: `assets/play/progression/skills.json`, `rewards.json`, the shot XP in
  `src/game/progress_rules.*` / `reward_rules.*`.
- Shared: the server's `right_cart` rule and the cart's F (`cart_fixes.md`
  owns them until merged), `src/game/game_tuning.h`, the content hash. A
  `protocol_version` bump only if a table or reducer changes; if so, bump last
  after bringing the tree up to date with `main`.

## 1. The skill and its XP

- Add `strength` to `skills.json` (standard curve, generic icon).
- Every struck shot pays Strength exactly as much XP as it pays `golf_swing`
  (today `shot_xp` in `rewards.json`, 25). Keep it data: `shot_xp` pays a list
  of skills, not a second hard-coded award. Paid through `progress_rules`
  offline and on the server alike, one `xp_award` key per skill so each pays
  once.
- Tests: one shot pays both skills the same; replayed or repeated events never
  pay twice; offline and server sums agree.

## 2. Standing a cart up alone at level 30

- A golfer with Strength level 30 or more stands a tipped cart up alone, online
  and offline, over the cart's `right_seconds`. Below it the two-player rule
  from `cart_fixes.md` holds, and offline a tipped cart stays down. The level
  is data (in the cart tuning or the cart item), not a constant in code.
- The server reads the level from the golfer's rows (`golfer_of`), never from
  the client.
- Tests: level 29 alone is refused online and does nothing offline; level 30
  alone rights it; two players below 30 still do; server and client agree.

## Checks

The test triad from AGENTS.md; the online check against a fresh local database
for part 2.
