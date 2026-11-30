# Daps: asked, not forced, and an animation that looks right

From the owner's list (`docs/ideas.md`: "dapping up should prompt someone
whether they want it, and the animation should be better (open hand,
velocity, sound, there are overlapping pipes for the arm)"). Read
[gameplay rules](../gameplay_rules.md) ("Social daps"),
[networking rules](../networking_rules.md) ("Paired Social greetings") and
[rendering rules](../rendering_rules.md) first.

## Orchestration

One Opus orchestrator owns this file, asks the owner the questions under
"Decide first" before building the part they block, gives each part to a
Sonnet implementer (one writer at a time; read-only reviewers alongside),
reviews every diff against AGENTS.md and runs the checks. Show the owner
before/after captures of the animation (first person, partner, observer)
before wiring part 2 in. When built, record the outcomes in the docs named
above and delete this file.

## Why

**Today:** `dap(expected_room, target)` (`server/golfpp_module/src/dap_reducers.h`)
starts a pair at once: the target never agrees. For the 1.4 s of a dap
(`player.json` `dap.seconds`) the target cannot walk, shoot or use an item
(`dap_busy` in `update_motion`, `take_shot`, `use_item`, ...). Dapping again
as each ends holds another player in place indefinitely, a round included:
a restriction with no reason behind it (AGENTS.md).

## Decide first (owner)

- [ ] **How the prompt looks.** Recommended: the target sees "<name> wants to
  dap" with the F key (in the world over the asker, like the interact
  prompt); F within a few seconds accepts, walking away or ignoring it
  declines. Or a HUD line?
- [ ] **How long an offer stands**, and whether a declined or expired offer
  blocks the same asker for a while (recommended: a short cooldown per pair,
  in data, so nobody is spammed with prompts).
- [ ] **Busy targets.** Recommended: an offer to someone addressing, swinging
  or seated is refused at once, never queued.
- [ ] **The sound** of the hands meeting: a new sound id in `sounds.json`,
  placed at the contact point.

## 1. The offer and the answer (server and client)

A `dap_offer` row (room-scoped, asker, target, expiry; one open offer per
asker), a reducer to offer and one to accept; the pair, its hold on walking
and the awards start only on accept, both participants checked again then
(reach, busy, room). Declines and expiries leave nothing. Protocol bump and
regenerated bindings; delete and republish the local database. The XP stays
as decided in the gameplay rules (once per accepted pair, no cap).
**Tests:** native rules for offer, accept, expiry, decline, busy and the
cooldown; a fault-harness test (`tests/sync_harness.h`) that an unanswered
offer never holds the target; the online check (`tooling/net/online_check/`
`social_checks.cpp`) daps through the prompt.

## 2. The animation

**Today:** `src/renderer/dap_pose.h` draws one procedural fist timeline for
first person, the partner and observers; the owner finds it badly broken:
a closed fist where an open hand is wanted, no sense of speed into the
contact, and the arm's pipes (shoulder to hand cylinders) overlapping. First
find and report the causes (pose maths, the arm built from overlapping
segments, timing shares in `dap` tuning) before changing anything. **Wanted:**
an open hand swung in with speed, meeting the partner's at the midpoint
with a sound, then released; the arm drawn as one clean limb from shoulder
to hand. Placement tests project both hands through the camera and assert
they meet on screen at contact for all three views, and fail on a wrong
sign.

## Running in parallel with other todos

Part 1 is a protocol change: bump last after updating from `main`, as
`cart_fixes.md` and `figure_cart_covers.md` also bump it. `movement_fixes.md` part 1
routes the dap's hold on walking through the one vertical step (a dap asked
for in the air waits for landing): build them one after the other. Part 2
touches only the renderer and `player.json` `dap`.

## Checks

The test triad from AGENTS.md; the online check against a fresh local
database; before/after captures in the final report.
