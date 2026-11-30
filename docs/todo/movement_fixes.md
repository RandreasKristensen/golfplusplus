# Movement: hanging in the air, and bunny hopping

From the owner's bug list (`docs/ideas.md`, 2026-11-30). Read
[gameplay rules](../gameplay_rules.md) and [networking rules](../networking_rules.md)
first. The long arm when walking with a club is kept on purpose for now
(owner): do not fix it.

## Orchestration

One Opus orchestrator owns this file, gives each part to a Sonnet implementer
(one writer at a time in its tree; read-only reviewers alongside), reviews
every diff against AGENTS.md, runs the checks, and asks the owner part 2's
question before building it. The parts are independent. When built, record
the outcomes in the gameplay rules and delete this file.

## Running in parallel with other todos

This todo can run in its own worktree beside the others if the owner allows
worktrees for the run (AGENTS.md otherwise keeps every agent on `main` with no
branches). The owner creates and merges it; the orchestrator does not commit,
branch or merge.

- Owns: `src/game/player_jump.h`, `src/game/walking.*`, the walking half of
  `src/game/movement_step.*`, server `movement_rules.*` (`play_move`),
  `tests/movement_tests.cpp`.
- Shared: `src/game/game_tuning.h` and `assets/play/tuning/player.json`
  (other todos add fields there), `docs/gameplay_rules.md`, the content hash.
  If a motion row or reducer changes, bump `protocol_version` last, after
  bringing the tree up to date with `main` (`cart_fixes.md` and
  `figure_cart_covers.md` bump it too).

## 1. Jumping and then interacting leaves me in the air

**Today:** hop with Space, press F (or start another interaction) in the air,
and the player stays hanging there.

**Wanted:** gravity always applies. An interaction asked for in the air starts
when I land (you cannot pick up a ball mid-air). Find every interaction and
handling state that stops the vertical step (F at balls, tees, bag, cart doors,
bag handling, club swaps, daps), on the client and in the server's
`play_move`, and route them all through the one vertical step
(`settle_on_foot` / `settle_vertical`).

**Tests:** for each interaction, started in the air: the player lands at the
normal time and the interaction then runs; the server agrees.

## 2. Bunny hopping (an owner departure from real golf)

**Owner decision:** well-timed hops build speed. Each hop taken within a short
window after landing, while turning correctly in the air, adds a little speed.
The ceiling is low, just above the cart's top speed (`top_speed_mps` 5.8), so
holding it is hard and only almost worth it. Mistimed hops or walking normally
drop back to walking speed.

**Ask the owner before building:** what "turning correctly" means, e.g.
Source-style air strafing (strafe key and mouse turning the same way) or just
turning the view in the air toward where you go.

- Lives in the shared movement step, so the server's `play_move` steps it
  identically online; deterministic, fixed steps, `det_math.h`.
- Tuning as data in `player.json` under a name for the departure (e.g.
  `bunny_hop`: the landing window, the gain per hop, the ceiling, how it
  decays).
- Document it in `docs/gameplay_rules.md` as an owner departure.

**Tests:** a perfectly timed chain climbs to the ceiling and never past it; a
late hop gains nothing; landing and walking decays to walking speed; without
the turn no speed is gained; server and client step the same.

## Checks

The test triad from AGENTS.md, `tooling/net/check_determinism.ps1` for part 2,
the online check against a fresh local database if the server changed.
