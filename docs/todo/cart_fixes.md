# Cart fixes: going over, standing up, tipping, boarding, the cursor

Bugs from the owner's list (`docs/ideas.md`, 2026-11-30). Read
[gameplay rules](../gameplay_rules.md) and [networking rules](../networking_rules.md)
first; rendering rules for part 2's presentation.

## Orchestration

One Opus orchestrator owns this file. It confirms each "today" below in the
code, gives each numbered part to a Sonnet implementer (one writer at a time
in its tree; read-only Sonnet reviewers may run alongside), reviews every diff
against AGENTS.md, runs the checks, and asks the owner the open questions
before building the part they block. Part 2 builds on part 1 and part 6 is built with part 2; parts 3 and 4
are independent of them and of each other.
When everything is built, record the
outcomes in the docs named below and delete this file.

## Running in parallel with other todos

This todo can run in its own worktree beside the others if the owner allows
worktrees for the run (AGENTS.md otherwise keeps every agent on `main` with no
branches). The owner creates and merges the worktree; the orchestrator does
not commit, branch or merge.

- Owns: `src/physics/cart_rollover.*`, `src/physics/cart_dynamics.*`,
  `src/game/golf_cart.*`, `cart_seats.h`, `interactables.*`, `ride_sync.*`,
  `cart_prediction.cpp`, `src/renderer/cart_batch.*`,
  `assets/play/items/cart/golf_cart.json`, server `cart_rules.*` and the cart
  reducers in `lib.cpp`, `tests/fixtures/reference/carts.json`.
- Shared with others: `protocol_version` in `src/game/net_types.h` and the
  generated bindings (also bumped by `figure_cart_covers.md`), `current_save_version`
  (`src/game/save_data.h`), `src/game/game_tuning.h`, server `lib.cpp`,
  `docs/gameplay_rules.md`. Bump versions and regenerate bindings last, after
  bringing the tree up to date with `main`, so two bumps never collide.

## 1. A tipped cart lies where it fell, by real physics

**Today:** the cart's row keeps its `position` where the tip started and only
changes `condition` to tipped. The fall is presentation: `cart_rollover.h`
turns the drawn cart a fixed quarter turn about its wheel line, the same on
any ground, so on slopes it floats. Its solid, F's reach
(`nearest_tipped_cart`, within `cart.board_reach` of the start pose) and the
server's `right_cart_rule` (reach to `cart.position`) all use the start pose:
an invisible wall where it began to tip, while the drawn cart can be walked
through. The owner has never been offered "stand it back up".

**Wanted:**

- The fall is simulated: the cart as a rigid body (its mass, cg height, track,
  wheelbase from the cart `spec`) pivoting over its downhill wheels onto the
  actual ground (`sample_area`), in fixed steps, until it comes to rest
  wherever the ground stops it. If the slope rolls it on past its side, it
  rolls; look up how real carts roll over rather than guessing. Pure, in
  `src/physics/`, `det_math.h` throughout, native/WASM deterministic
  (`tooling/net/check_determinism.ps1` covers it).
- The resting pose (position and full orientation) is the cart's one truth:
  online the server simulates the fall and writes the pose into the cart row
  (a protocol bump); clients play the same fall from the row so everyone sees
  the same, ending exactly on the row's pose. Offline the same physics; the
  save keeps the lying pose (bump the save version if its shape changes).
- From the resting pose: its solid in the one collision list
  (`play_area::solids` plus dynamic solids), F's reach, the server's reach,
  and a bag on it (`fallen_bag`). No other collision list.
- Find out why F never offered righting (likely the reach above, but confirm).

**Tests:** the fall on flat ground, across a slope and down a steep one comes
to rest on the ground (never floating or buried); the solid and F's reach are
at the resting pose; the old start pose is no longer solid; server and client
agree on the pose.

## 2. Standing it up takes two players

**Owner decision:** one person cannot lift a 450 kg cart. Online, a tipped cart
is stood up only while two different golfers hold F at it within reach for the
cart's `right_seconds`. Any two golfers in the room may help, not only the
owner. Offline it cannot be stood up at all, except alone at Strength 30
(part 6). Righting stands it on its wheels where it lies,
yaw kept, and plays the cart turning back upright.

- Server: a helper registers with the cart while holding; the rule rights it
  only with two distinct holders present together; letting go withdraws. A
  refused attempt restores the whole row (networking rules).
- One golfer alone pushes and nothing moves. **Owner decision:** it is shown
  in the world, the figure straining against the cart while F is held, seen
  alike by everyone; no message.
- Document the two-player rule in `docs/gameplay_rules.md`.

**Tests:** one holder never rights it; two do after `right_seconds`; one
letting go early stops it; offline F on a tipped cart does nothing; the righted
cart stands on the ground at the resting place.

## 3. Carts tip less easily

**Today:** carts go over at seemingly random moments on steep courses. The
spec has `cg_height_m: 0.64`, `track_m: 0.95` and `tip_seconds: 0.25`.

**Wanted (owner):** a categorical fix, carts a bit more resistant. First find
what tips them: steady slope, turns, or the ground's sharp 2 m edges kicking
the cart sideways (the importer plan's smoothing will reduce those). Then look
up a real cart's static stability (published tilt-table or cg data) and use
real numbers. If they still tip more than the owner wants, extra resistance is
an owner departure: name it in the cart spec, document it in the gameplay
rules and test it.

**Tests (reference, `tests/fixtures/reference/carts.json`):** a full-lock turn
at top speed on flat ground never tips; steady driving across a slope below
the static tip angle never tips; a curb-height step does not tip it.

## 4. Someone boarding my cart makes us jump about

**Today:** sitting in my cart, when one particular player got in, the rider,
the cart and I teleported around for about two seconds before the seat took,
20+ times in a row (only with that player, so likely latency or a stale row).

**Wanted:** boarding is smooth for both: my cart and I never move while I sit
still, and the rider walks in and sits. Start at `ride_sync.h`, `board_cart`,
`cart_prediction.cpp` and `sync_reconciliation.cpp`. Reproduce it in
`tests/sync_tests.cpp` with the fault harness (`tests/sync_harness.h`: latency,
reordering) before fixing, then fix by the networking rules (confirmed seats,
whole-row restores, complete snapshots). Verify against the local database
(`tooling/net/online_check/`).

## 6. Standing it up alone at Strength 30

Built with part 2, on the same rule. A temporary, deliberately simple use of
the Strength skill (owner, 2026-11-30); `docs/todo/skills.md` section 13 is the
full plan it is later reworked into (lone righting at level 60). The skill and
its shot XP exist (see the gameplay rules' Shot XP).

- A golfer with Strength level 30 or more stands a tipped cart up alone, online
  and offline, over the cart's `right_seconds`. Below it part 2's two-player
  rule holds, and offline a tipped cart stays down. The level is data (in the
  cart tuning or the cart item), not a constant in code.
- The server reads the level from the golfer's rows (`golfer_of`), never from
  the client.
- When built, update `docs/todo/skills.md` section 13 to say what exists.

**Tests:** level 29 alone is refused online and does nothing offline; level 30
alone rights it; two players below 30 still do; server and client agree.

## Checks

The test triad from AGENTS.md, the determinism check for part 1, the online
check for parts 1, 2, 4 and 6 against a fresh local database (delete and republish
it on every module change).
