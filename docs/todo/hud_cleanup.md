# HUD cleanup: a wristwatch for the time, a clearer bag sign, a quieter club UI

The owner wants less on-screen UI (`docs/ideas.md`: "Time would be a watch and
an animation to look at it"; "clean up ui? the date and shit on the screen, the
club selection, the club display"). Read [rendering rules](../rendering_rules.md),
[gameplay rules](../gameplay_rules.md) (the watch key and the picker are input),
[content rules](../content_rules.md) (the watch model, text) and
[networking rules](../networking_rules.md) (the mode label, and part 3's
replicated watch) first.

## Orchestration

One Opus orchestrator owns this file. Show previews before wiring art in: the
watch through `tooling/art/preview_prop/`, the bag signs and club UI as a
rendered sheet of the overlay at 360 lines. Then give the parts to Sonnet
implementers, one writer at a time; read-only reviewers alongside. Review every
diff against AGENTS.md, run the checks, update the docs named in each part, and
delete this file when built.

Parts 1, 2, 4, 5, 6 and 7 are independent; none of them touch the protocol or
the save. Part 3 depends on part 2 and follows part 6's pattern; it bumps
`protocol_version` (bump last, after bringing the tree up to date with
`main`, as other todos bump it too). Part 1 takes the time off the screen and
part 3 puts it on the wrist, so ship them together or 3 first.

- Owns: `src/renderer/hud_overlay.cpp`, `hud_boxes.h`, `osd_overlay.*`,
  `vcr_overlay.*`, `src/core/vcr_frame.*`, `mode_label` in
  `src/core/render_frame.cpp`, `held_props.*`, the grip lines in
  `remote_avatar_batch.cpp`, the new watch files.
- Shared: `assets/interface/text/en.json`, `styles.json`, `settings.json`,
  `render_data.h`, `effect_shelf_layout.h` (it keeps clear of the club label),
  `key_bindings.cpp`, `player.json`; for part 3 the server module, the
  bridge's C structs, `protocol_version` and the generated bindings.

## 1. Take the room, the date and the time off the screen

**Today:** online, the mode label (top centre, `mode_label` in
`src/core/render_frame.cpp`, text `hud.mode.online`) reads
`{course}\nROOM {room}  {players}`. The camcorder datestamp (bottom left,
`draw_datestamp`, `make_render_vcr` in `src/core/vcr_frame.cpp`) burns in the
course clock's time and date, with a `datestamp` setting to turn it off;
offline its top line is `OFFLINE`.

- The mode label shows the course name only: `ROOM {room}` and the player
  count go. `RECONNECTING...` stays: it is a real status.
- Remove the datestamp's time and date from the overlay, the `datestamp`
  setting, `render_vcr`'s datestamp fields and their text keys, and
  `make_render_vcr`'s date work. Keep `make_datestamp`'s time format and
  `place_clock_text`: the tee book, the departure board and the watch (part 3)
  use them. If a date formatter has no other user, delete it.
- `OFFLINE` must stay visible, because the two progress stores are never
  confused. Offline, the mode label shows the course name with `OFFLINE`
  just below it, smaller and grey (its own text style in `styles.json`).
  Delete the bottom-left burn-in box (`datestamp_box`).
- Check how a settings file that still holds `datestamp` loads: an unknown key
  must not fail the load (alpha: no migration, but no crash either).
- Docs: rendering rules (the pipeline lines that name the datestamp), the code
  map's hub row (`place_clock_text` "the datestamp's" wording), the
  networking rules' tee-time line, and the `vcr_overlay.h` and `vcr_frame.h`
  header comments.

## 2. The watch model

A simple, unbranded digital watch after the Hamilton PSR Digital Quartz, ref.
H52414131. Real numbers (hamiltonwatch.com): cushion case 41 x 35 mm, 13.3 mm
thick, steel, green digits on a black screen.

- `assets/world/props/wristwatch.json`, drawn from the prop pieces
  (`src/renderer/prop_pieces.h`) or by a script: a rounded cushion case in
  brushed steel, a black glass screen inset, one pusher on the right side, and
  a steel link bracelet that runs into the case. No name, logo or text on the
  case. Real size; the first-person view may enlarge it as held props are, by
  a named factor in data.
- The screen shows the time from `place_clock_text`: the place's in-game
  clock, never real time and no date. The digits are green and
  self-lit, so they read at night and in rain. They go through the scene and
  the camcorder like the hub clocks' boards (`prop_boards`, rendering rules:
  never letters made of geometry). The boards are placed once per course and
  the watch moves every frame, so find out whether the board text path can
  follow a moving frame; if it cannot, propose the smallest addition before
  building one.
- Worn on the left wrist of a right-handed golfer, the right wrist of a
  left-handed one (`handedness`), by my figure and everyone else's, so others
  see the watch on any figure close enough (no new replicated state).

## 3. Looking at the watch

- Holding Q raises the arm and turns the wrist so the screen faces the eye;
  releasing it lowers the arm again: held like the rangefinder (Ctrl), the
  map (M) and the scorecard (Tab). `game_input::watch_held`, read as an intent.
- The arm and watch are drawn the way the dap hand is (`dap_hand_pose`,
  `append_dap_hand`; `src/renderer/dap_pose.h`): one pose for my view, my
  figure, other figures and shadows (rendering rules, "One animation, seen
  alike by everyone"). Use that arm, not a second arm drawing. Own the pose in
  a new `src/renderer/watch_pose.h` (the owner wants each animation in its own file,
  so it can be swapped later). Raise and lower times, the arm's end position
  and the view's tilt toward the wrist go in `player.json` under `watch`
  (required; the loader fails without them).
- Presentation only: it never changes movement, aim or a shot. The camera may
  tilt slightly down toward the wrist while it is held and return when it is
  released; mouse look stays free.
- Restrict it only for a physical reason: allowed walking, standing, riding
  and driving (the wheel hand stays on the wheel; the watch arm comes up). Not
  during a swing, because both hands are on the club. At address, raising
  the arm takes that hand off the grip and puts it back when the key is
  released; the setup is not changed.
- Others see me check my watch. Holding it is replicated: a server row (or a
  field on an existing one, whichever the networking rules' one-truth rule
  fits) with its server start time, predicted locally and acknowledged; a
  `protocol_version` bump and regenerated bindings. Offline needs none of it.
  Every figure, mine and others', raises its arm from that start time through
  the one pose.
- Tests: projected through the camera, the screen's centre is on screen and
  faces the camera when fully raised, and is off screen when lowered; a
  left-handed golfer wears it on the right wrist (a wrong side must fail); the
  first-person and figure poses agree in the holder's frame. The digits read
  the place's clock at a fixed game time.

## 4. Where my bag is: a new sign, top left

**Today:** `draw_bag_pictogram` (`src/renderer/osd_overlay.cpp`) draws three
12-pixel line drawings left of the club label: a bar on wheels (cart), a stick
figure (back), a bar on a line (ground). The owner finds them meaningless, and
they sit among the effect squares.

- Move the sign to the top-left corner, freed by part 7; lay it out from a
  box in `hud_boxes.h` so nothing overlaps.
  Update `mode_label_box`'s comment and the effect shelf's room to the left.
- One bag drawn the same way in all three, so the eye learns the bag first and
  then reads where it is: a filled bag silhouette (body, strap, three club
  heads over the top), in the OSD's pixel style with its one-pixel black edge,
  about 16 UI pixels high.
  - On a cart: the bag upright on a cart's side shape, a wheel under each end.
  - On my back: the bag across a shoulder outline (head and shoulders), its
    strap over the shoulder.
  - Set down: the bag leant back on its two stand legs, as `bag_batch.h`
    draws it, on a ground line.
- Show the three on a preview sheet for the owner before wiring them in.
- Docs: the code map's OSD row ("where my bag is"), the `osd_overlay.h`
  header.

## 5. The club in hand and the club picker

**Today:** the club label is always shown top right: a panel with the short
name over the full name (`draw_club_label`, `club_label_box`). The picker (F at
the bag, `draw_club_picker` in `src/renderer/vcr_overlay.cpp`) lists every club
down the right in datestamp text, marking the highlighted one with `>` and the
one in hand with brackets, plus a hint line `W/S CHOOSE  F TAKE  ESC CLOSE`.

Proposal: show what a golfer would know and need at that moment, and nothing
the rest of the time.

- **The club label only when it matters.** A golfer knows what they carry, so
  hide the panel while walking and driving. Show the club's short name at
  address, beside the swing clock (bottom right), where the shot is set up, and
  briefly after a club is taken (fading over a tuned time). The top-right panel
  and `club_label_box` go; the effect shelf and XP drops are re-anchored to
  the top-right corner. Walking players can still see the carried club on
  their figure's side.
- **A compact picker at the bag.** Instead of the whole bag as a column, show a
  short vertical strip near the screen's right middle: the highlighted club
  large and full-named, two neighbours above and below dimmed, a fade at each
  end where the bag continues. The club in hand gets one plain mark (a small
  filled square, not brackets), and the highlighted row is the large one (no
  `>`). The wheel, W/S, arrows, click and F already work; keep them.
- **Hints once, not always.** Show the picker's and the bag's key line (`F
  CLUBS  B BAG`) only while the `interact_prompt` setting is on, which
  already governs the F prompt, so a player who knows the keys can turn them
  all off at once.
- **Names only (owner decision).** The picker shows club names, never carry
  distances or a recommended club.
- **Physical later.** The fully diegetic picker (looking into the bag, the
  highlighted club lifted) needs the bag model to hold one head per club; out
  of scope here. Carrying more than one club from the bag (real golfers walk
  to the ball with two or three) is a gameplay change for the owner to decide,
  not part of this todo.
- Docs: rendering rules' effect-shelf and XP-drop lines (they place
  themselves against the club label), the code map's effect-shelf row, the
  `vcr_overlay.h` header.

## 6. One animation for every view, and others' beer

The owner's rule is in [rendering rules](../rendering_rules.md) ("One
animation, seen alike by everyone"). Today it is broken by the held props:
my can uses `camera_held_grip()` (`src/renderer/held_props.h`) while other
players' figures type their own can and cigarette numbers
(`remote_avatar_batch.cpp`, the `holder.grip` lines), so their can is the
wrong way round and pours backwards (moved here from `picture_fixes.md`).

- Give each held prop one grip and one timeline in the holder's frame, used by
  the first-person holder and the figure holder alike; a view supplies only
  its frame (camera or figure head) and scale. Delete the figure's own grip
  numbers.
- Go through every animation the rule names (smoking, drinking, dap, swing,
  bag handling, and the watch from part 3) and list any other view-specific
  copies of grips, paths or timings, or animations only their owner sees.
  Fix them in the same way, or report them to the owner where the fix needs
  a protocol change.
- One test per animation poses it in both frames and fails when they differ
  in the holder's frame; for the can, the stream leaves the opening outward,
  projected through the camera (a wrong sign must fail).

## 7. Take the stroke counter off the screen

**Today:** `draw_stroke_ticks` (`src/renderer/hud_overlay.cpp`) draws the
hole's strokes top left as tally marks (a tall mark per ten, a short one per
stroke). The owner wants it gone (2026-11-30): a golfer counts their own
strokes, and the scorecard (Tab) shows them.

- Delete `draw_stroke_ticks`, its call, and `render_data::stroke_count` if
  nothing else reads it (the ball row's `stroke_count` in `net_types.h` is
  game state and stays). Update `hud_boxes.h`'s comments that keep clear of
  the ticks.
- Docs: any rendering-rules or code-map line naming the ticks.

## Checks

`cmake --preset test`, `cmake --build build/test`, `./build/test/golf++-tests`;
warning-free. The visual placement tests above, the overlay layout's boxes
not overlapping at 4:3 and 16:9, and a look in the real app online and offline,
day and night.
