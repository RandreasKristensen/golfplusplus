# Movement updates at scale, without losing feel

Read [networking rules](../networking_rules.md) (motion, "Uncapped-world
limits", "Shots meet movement as it is played") and
[gameplay rules](../gameplay_rules.md) first.

## Orchestration

One Opus orchestrator owns this file. First a read-only Sonnet researcher does
part 1 and reports; the orchestrator takes the findings and the options to
the owner before anything is built. Then Sonnet implementers (one writer at a
time; read-only reviewers alongside), every diff reviewed against AGENTS.md,
the checks run. When built, record the outcomes in the networking rules and
delete this file.

## Why

**Today:** `update_motion` (`server/golfpp_module/src/lib.cpp`) has no limit on
how often a client may call it, and before it can tell a call is a repeat
(`play_move` `repeated`) it builds the room's movement world
(`room_move_world`: every cart and avatar in the room, effects, weather).
Worlds are uncapped, so one client sending in a tight loop costs the server
work in proportion to the room. The fix must not cost feel: my own movement
is predicted and must stay instant; others must look smooth and close to
where they are.

## 1. Research (read-only)

- How it works now: the client's send rules (`src/game/motion_sync.h`,
  `should_send_motion`, `net.contact_send_interval_seconds` 0.05 s near a
  flight), what one call costs the server (`room_move_world`, `play_move`),
  and how others are drawn between rows (extrapolation, interpolation,
  `ride_sync.h` for riders).
- How games do this at scale, with sources: client prediction with server
  reconciliation, fixed send rates and input batching (as `update_motion`
  already batches steps), snapshot interpolation of others a little in the
  past (Source, Overwatch, Valve's networking notes), interest management by
  cell (as `my_avatar_motion` does), per-connection rate limits and leaky
  buckets, cheap rejection before expensive work, and what SpacetimeDB
  itself offers or recommends for high-frequency reducers.
- Measure: server cost per call against room size (native movement tests
  extended to 200 already count queries), and what a send rate of, say, 10,
  20 or 30 per second looks like to others at the latency the fault harness
  (`tests/sync_harness.h`) models.

## 2. Owner decision

The researcher's options and what each feels like, put to the owner: the
send rate, how far in the past others are drawn, and what happens to a client
sending too fast (refused, or merged into its next batch).

## 3. Build as decided

At least: the cheap checks (`client_time`, `step`, the mover row) before
building the room's world, so a repeat or an early call costs almost nothing;
a per-account budget of motion calls, in `network.json`, generous enough that
an honest client at its send rate never meets it. **Tests:** a flood of calls
costs a bounded number of queries; an honest client at its rate is never
refused; others' drawn positions stay within a tolerance under the fault
harness's latency and loss.

## Checks

The test triad from AGENTS.md; the online check against a fresh local
database; the three-minute soak with loss and jitter (development procedures).
