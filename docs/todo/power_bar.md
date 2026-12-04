# The power bar: how strength is set for putts and full shots

The owner wants the putter to have more top-end power (real putts can go a
long way), and the way a shot's power is set and shown designed properly,
probably with putting as its own thing (`docs/ideas.md`, 2026-11-30). This is
a design todo first: **nothing is built until the owner has answered**. Read
[gameplay rules](../gameplay_rules.md) and [rendering rules](../rendering_rules.md)
first.

## Orchestration

One Opus orchestrator owns this file.

1. **Research (read-only Sonnet):** describe how power works today, for putts
   and full shots: the swing (swipe back, swipe down) in `src/game/swing.h`,
   the dials in `src/game/shot_setup.h`, the swing clock in
   `src/renderer/osd_overlay.h`, the putter's `spec` in
   `assets/play/items/club/putter.json` (`speed_at_99` 4.0 m/s,
   `stock_backswing` 0.5), and how far a full putt rolls at common stimps. Look
   up how far real golfers can putt and the ball speeds involved, with sources.
2. **Ask the owner** with that in hand, one topic at a time, before designing:
   - Putting: how a putt's length is chosen and felt (backswing length,
     tempo, a separate control?), whether putting gets its own display or
     none, and the longest putt a full stroke should give.
   - Full shots: what the owner likes and dislikes about the swing clock;
     whether power is shown at all; how overswing and mistiming should feel.
   - Where the display lives, per the UI rule that it should be minimal and
     preferably a physical thing in the world.
   - The putter's low end and the clock's marks (below).
3. Write the agreed design into this file and get the owner's yes.

## The putter's low end (owner, 2026-12-02)

The lowest quarter of the putter's backswing rolls only a metre or two, so
it is all but useless. Today `putting_speed_share` in
`assets/play/tuning/swing.json` is a straight line, [[0, 0.03], [1, 1]], and
a ball's roll on a green grows with its speed squared, so the roll grows with
the backswing squared: the lowest quarter covers about a sixteenth of the
putter's range. Options for the owner:

1. *(Recommended)* Reshape the curve so the roll grows about evenly with the
   backswing (the speed share near the square root of it): the lowest tenth
   covers tap-ins up to about a metre at a common stimp, and every share of
   the bar is a useful length. Data only; golden shots updated.
2. A fixed tap-in speed at the very bottom of the bar, the rest as today.

## Marks on the swing clock (owner, 2026-12-02)

Setting a part swing, such as four sixths of a 9-iron, is hard to repeat.
Real golfers use Pelz's clock system (backswing to 7:30, 9, 10:30). Proposal:
minor marks on the clock like a watch's second marks, larger at the quarters,
and one wheel step moving one mark (a modifier for the fine steps today's
`backswing_step_*` give). For the owner:

- How many marks (sixths, tenths, twelfths) and whether the putter's clock
  has its own.
- Whether a mark is a share of the backswing or of the club's distance:
  `speed_share` is not a straight line (half a backswing is 62% of the
  speed), so "4/6 of a 9-iron" by backswing is not 4/6 of its carry.
- Whether the chip and pitch bands (`docs/todo/skills.md` section 3) are
  shown on the clock.
4. Build it with Sonnet implementers (one writer at a time in its tree;
   read-only reviewers alongside), reviewing every diff against AGENTS.md.

The putter's top end: raise it to the agreed real figure, with its source in
`tests/fixtures/reference/` (as `bag_targets.json` does for the other clubs)
and the frozen golden-shot content updated for any new tuning fields. A swing
change goes through the shared shot path, deterministic, so the server agrees.

When built, record the outcome in the gameplay rules and delete this file.

## Running in parallel with other todos

This todo can run in its own worktree beside the others if the owner allows
worktrees for the run (AGENTS.md otherwise keeps every agent on `main` with no
branches). The owner creates and merges it; the orchestrator does not commit,
branch or merge.

- Owns: `src/game/swing.*`, `shot_setup.*`, `address_play.*`,
  `src/renderer/osd_overlay.*`, `assets/play/items/club/putter.json`, the
  golden-shot fixtures.
- Shared: `src/game/game_tuning.h` and `assets/play/tuning/*.json`, the content
  hash; the sent setup (`src/game/sent_setup.h`) and `protocol_version` if what
  others see of a setup changes (bump last, after bringing the tree up to date
  with `main`).

## Checks

The test triad from AGENTS.md, `tooling/net/check_determinism.ps1`, and
`tooling/shot_lab/` for the putter's distances.
