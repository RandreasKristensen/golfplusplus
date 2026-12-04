# Touchpad swipes as the right button, and R looking at what I aim at

From the owner (2026-12-01). Read [gameplay rules](../gameplay_rules.md) (input,
the touchpad rule and the address look) and
[rendering rules](../rendering_rules.md) (the effect cursor and its hover)
first.

## Orchestration

One Opus orchestrator owns this file, gives each part to a Sonnet implementer
(one writer at a time in its tree; read-only reviewers alongside), reviews
every diff against AGENTS.md and runs the checks. The parts are independent.
When built, record the outcomes in the gameplay rules and delete this file.

- Owns: `src/core/key_bindings.*`, `src/core/effect_cursor.*`,
  `src/game/address_view.*`, the look half of `src/game/address_play.cpp`.
- Shared: `src/core/input.*`, `src/core/event_loop.cpp`,
  `src/game/game_input.h`, `src/game/game_tuning.h` and
  `assets/play/tuning/player.json` (other todos add fields there), the content
  hash.

## 1. Two fingers are the right button

The owner's rule (gameplay rules): two fingers moving on a touchpad are the
right button held and dragged, 1:1, everywhere.

**Today:** the right button held and dragged turns the stance looking up
(`stance_drag_yaw`) and swipes looking down; held on foot it frees the cursor
to hover the effect shelf (`wants_effect_cursor`). Two fingers across only
ever swipe (`wheel_x` in `game_input_from_keys`); two fingers do not aim
looking up and do not free the cursor on foot.

**Change:** turn two-finger travel into the same right-held-and-dragged state
the mouse makes, in one place in `src/core/`, so every caller of the right
button gets the touchpad for free and a new right-button action needs no
extra work. The two fingers' travel is the drag's mouse travel (a scroll
moves no pointer by itself), scaled by a tuned factor so a swipe feels the
same. After the fingers stop, the right button counts as held for a short
tuned grace, since a touchpad cannot hold it, so a one-finger move then hovers
the shelf. A short two-finger touch stays a drag, never a right-click (the
right-click is a click). The club picker keeps its two-finger up and down
steps. A test drives `game_input_from_keys` with a mouse right-drag and the
equal two-finger travel and asks for the same `game_input`, at address
looking up, looking down and on foot.

## 2. R looks at what I aim at

**Today:** R turns between two fixed framings (`target_look`, `down_look`):
up is 90 degrees down the line at -6 degrees pitch whatever the club. For a
putt that is far over the hole and the ball is out of view; a putter never
needs to look up like that.

**Change (owner, 2026-12-01):** no putter special case and no flag. R looks
along the stance's aim line at the point it would send the ball: the nearer of
the club's stock carry and the hole's distance along that line. The pitch
follows from the eye height and that point. When the ball and that point both
fit in the view, it frames both with the ball near the bottom edge; when they
do not (any full shot), the point wins. So a putt looks at the hole with the
ball in view, a wedge into a green looks at the green, and a drive looks down
its landing area. A golfer laying up, playing a dogleg or aiming off for wind
or break looks where they aim; T and the right-click aim at the view's
centre, so the look never undoes the aim. `address_target_yaw_degrees` and
`address_target_pitch_degrees` go if nothing else reads them.

Tests project through the address camera: on a fixture green, R on a 5 m
putt puts the hole near the screen centre and the ball on screen; a full shot
centres the point at the club's carry; a wrong sign of pitch or yaw must fail.

## Checks

The test triad from AGENTS.md, plus a touchpad by hand: aiming looking up,
the swing looking down, and hovering the effect shelf on foot.
