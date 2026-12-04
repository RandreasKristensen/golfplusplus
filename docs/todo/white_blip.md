# The white blip: a line down the screen with a box in its middle

The owner (2026-12-02) sees a thin white line from the top of the picture to
the bottom with a crisp white box on it, wider than tall. Read
[rendering rules](../rendering_rules.md) first.

## What the owner has seen

- It has happened in many different places, on more than one hole.
- It needs a very exact spot and a very exact direction: a step or a small
  turn makes it go. While moving it flashes by for a frame; standing in the
  right place it stays.
- Whether a flag is always in line with it is not known (neither confirmed
  nor ruled out). Once it was just above a distant green, where its flag
  would stand (screenshot: Hedensted, probably hole 4, online, overcast day,
  standing by a cart on a path).

## Orchestration

One Opus orchestrator owns this file, one Sonnet implementer (read-only
reviewers alongside), every diff reviewed against AGENTS.md. Show the owner
the captured view before and after. When fixed, record the outcome in the
rendering rules and delete this file.

## What the screenshot shows

- **The line is the camcorder's CCD smear**, not geometry: it is drawn over the
  nearest grass and the trees in front, so it is added after the scene
  (`camcorder_smear.frag`). The smear sums its whole column, so one
  non-finite scene pixel makes the column's sum, and its fade
  (`smear_fade`, from the column's mean row), non-finite from top to bottom:
  as bright everywhere, as seen.
- **The box is the bloom** spreading the same value: `camcorder_bloom.frag`
  sums 9 x 3 taps of the quarter-size copy, wider sideways than up and down. A
  NaN or infinity in any tap makes the whole sum non-finite: a crisp box the
  kernel's size, wider than tall.
- So a few scene pixels are non-finite or far past `smear_threshold`. Yet the
  rest of the picture is exposed normally, though the iris meters the
  quarter copy's mean (`camcorder_downsample.frag`, mipmapped): whether the
  scene's and the copy's R11G11B10F targets keep or drop such values is open;
  a capture lists the exact values (NaN, infinity or a huge number) and
  settles it.

## 1. The owner catches it (built: waiting on a capture)

With `GOLFPP_GOD=1`, F9 saves the view just drawn to the game's pref
directory, `captures/capture_<time>.json` (course, camera, renderer clock,
course hour and date, weather and wind drawn, rangefinder, picture size, and
the scene's non-finite and over-threshold pixels) beside the scene as floats
(`.f32`). The log line says how many faulty pixels it found. Replay it with
`golfpp-picture-check --capture=<file>`: the same view through the whole
renderer, its faulty pixels listed, and when there are any, drawn again
without trees, ponds and the placed world to say which drew them. Copy each
capture where it was seen into `tooling/picture_check/captures/`; `--captures`
replays them all.

Online views replay without the other players, carts and balls; if a capture
replays clean, that is the lead.

## 2. The game catches it itself (to build)

The owner has held the blip on screen once in many hours: F9 alone will not
catch it. Instead, every frame in god mode:

- The camcorder already reduces the scene to its mean for the iris. Also
  reduce it to its largest exposed brightness, and read both back one or two
  frames late through a pixel buffer, so nothing waits on the GPU. A
  non-finite mean, or a maximum past `smear_threshold` where the scene's own
  sky and sun would not put it, is a blip.
- Keep the last few frames' capture (camera, clock, weather: cheap) and, on a
  blip, write the capture of the frame that drew it, as F9 does, at most one
  per few seconds. The log says so; the owner just plays.
- Measure that it costs nothing visible (`GPU` timings before and after).

## 3. A sweep finds it without anyone playing (built: running)

`golfpp-picture-check <courses> --blip-sweep [--hole=N]`
(`blip_sweep_check.h`): on each hole, eyes along the line of play and round
the green look towards the flag through many small turns, overcast, clear and
at night, about a minute per hole per weather. Each faulty view is written to
`build/<preset>/blip_sweep/<course>_<n>.json`; replay one with `--capture=`.
Hedensted hole 4 is clean in all three. A first run over every course
(Hedensted first) logs to `build/test/blip_sweep/sweep.log`. Copy a finding
into `tooling/picture_check/captures/` once it is understood.

If the sweep finds nothing, the blip needs something it does not draw (other
players, carts, balls, rain) or another place: then build part 2.

## Leads (unconfirmed)

An exact spot and direction means something lining up: a ray grazing an
edge, a value dividing by something near zero, a depth or stencil tie.

1. **The cups' stencil** (`world_marker_renderer.cpp` `use_stencil`): the
   hole is found by counting the faces of a cylinder (`mark_holes`), then the
   inside is drawn with depth `GL_ALWAYS` where the stencil is not 0. A wrong
   count at a grazing angle would draw over everything, as the box is.
2. **The flagsticks' exact pole shadow** (`flagstick_cover` in
   `assets/picture/shaders/shadow_map_light.glsl`): screen derivatives of a
   world position rebuilt from shadow coordinates, used by ground, grass,
   trees, tree images and props. Its divisions are guarded; a derivative taken
   inside a caller's non-uniform branch would not be. Not in 0.3.0, where
   the blip was seen, so not its cause there (0.3.0's shaders are otherwise
   today's).
3. **The pole widened with distance** (`flagstick_draw_radius`).
4. Anything else: the replay says what drew the pixel.

The wind specks' undefined near fade (`smoothstep(0.0, 0.0, ...)`) is fixed:
`wind.speck_near_fade` in `lighting.json`, and no streak's fade may be 0.

## 4. Fix at the source

Fix the shader or data that makes the value; do not hide it in the camcorder.
A GL-free mirror of the fixed arithmetic gets a test with the captured
inputs (as `renderer/flagstick_shadow.h` mirrors the pole shadow).

## Checks

The test triad from AGENTS.md; `--captures` replays every kept capture with no
non-finite or over-threshold pixel; the owner looks at the same spots again.
