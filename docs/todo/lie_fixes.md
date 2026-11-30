# Lies: sloped stances and bunkers

Owner, 2026-11-30: sloped lies, bunkers most of all, are often impossible to
play. Read [gameplay rules](../gameplay_rules.md) first. When built, record
the outcomes in the gameplay rules (beside the heavy rough paragraph) and
delete this file.

## What is wrong today

`stance_at` (`src/game/shot_simulation.cpp`) samples one point under each
foot, 0.7 m beside the ball, and `lie_delivery` (`src/game/delivery.cpp`) puts
the whole slope on the club, uncapped: the face turns `atan(tan(loft) sin(tilt))`
and loft and attack both gain all of `uphill`. A bunker is 0.9 m deep over a
1.5 m smoothstep lip (31° average, 42° steepest), so a ball 0.7-1.5 m inside
its edge reads 30-39° below the feet and up to 42° uphill. Worked through
`impact` with the shipped sand wedge (stock, face open 30°):

| Ball below feet | Launch | Start line | Spin axis |
|---|---|---|---|
| flat | 41° | 21° right | -26° |
| 10° | 43° | 31° right | -36° |
| 20° | 45° | 40° right | -43° |
| 30° | -47° (into the sand) | 47° right | -47° |

Three causes: the stock bunker setup opens the face without aiming the stance
left, so even a flat bunker shot starts 21° right; the full slope reaches the
club; and past about 90° of spin loft `impact` breaks (`cos(spin_loft)` goes
negative and the ball is driven down).

## 1. `impact` never breaks

In `src/physics/impact.cpp`, a strike whose spin loft reaches 90° must still
launch the ball forward and up. Real golf: a face turned that far is a glancing
blow, ball speed collapsing towards nothing, never a ball driven backwards or
down. Keep the face-to-path angle short of where the spin loft reaches 90°
(or compute the glancing case directly), physically, with no tuning. Test:
sweep face against path to ±89° and spin loft to 89° for every shipped club,
from every lie; every launch has launch angle ≥ 0, finite speed and spin.

## 2. The stock bunker setup aims left

Real technique: open the face, aim the body left. `stock_setup`
(`src/game/shot_setup.cpp`) from sand sets `aim_angle` (the path) to the
player's aim plus `face_share × open`, towards the golfer's lead side
(`hand_sign`), so the stock explosion starts at what the player looked at and
cuts a little. Only bunkers (owner): sidehill lies keep their push, which the
player reads from the start line. Check `shot_number.cpp`'s
`full_stock_swing`, `shot_ability.cpp`'s stock comparison and
`set_up_as`, which all compare against the stock setup. Tests: the stock
sand wedge shot on flat sand starts within 2° of the aim for both hands; a
fairway stock setup is unchanged.

## 3. The golfer absorbs part of the slope (owner departure)

A real golfer adjusts their posture to a slope (grips down, bends more, widens
the stance), so only part of the slope reaches the club, and nobody can stand
on a 40° bank. Owner decision: share plus cap, as data in `lies`:

- `stance_tilt_share`: the share of the slope the club takes (start at 0.5).
- `max_stance_degrees`: the largest stance angle any lie produces (start at
  15-20°), for `ball_above_feet` and `uphill` both.

Applied in `lie_delivery` and to `lie_contact::ground_slope`, so the
explosion's entry stays consistent with the delivered loft. Look up sidehill
and uphill direction and launch numbers (TrackMan or instruction data for a
7-iron at 5-10° of slope) and set the share so a fairway lie matches them; the
lie tests then check against those numbers, not today's full slope. Name the
departure in `game_tuning.h`, document it in the gameplay rules, and test:
a 40° slope plays like `max_stance_degrees`; a 10° slope moves the start
line by the share. Add the fields to the frozen golden-shot tuning copy.

## 4. A stance stands on its footprint, not two points

Each foot's height is the mean of a few `sample_area` points over a foot's
footprint (sizes in `lies`), so a lip's single point no longer decides the
stance. In a bunker the feet dig in: measure them a few centimetres under the
sand (look up a typical depth). Test on a fixture bunker: a ball at the
bottom 2 m from the edge reads a level stance; one 1 m inside reads a slope
no steeper than the lip's own.

## 5. The start line is a share of the shot

`preview_shot` (`src/game/address_play.cpp`) draws the first fixed 10 m
(`shot_preview.start_line_meters`) of a full shot. Owner: draw a share of the
shot's predicted length instead (`shot_preview.start_line_share`, start at
0.25 of carry, still ending where a short shot first comes down; a small
minimum in metres so a chip still shows a line). Replace
`start_line_meters`; the putting line is unchanged. This tells the player
about how far a shot goes, which the code's "how far it goes is the player's
to know" comment ruled out: that is the owner's new decision, so rewrite the
comment. No other new stance UI (owner): the start line already includes the
lie. Test: a driver's line is longer than a wedge's, both by the share.

## Order and checks

1 and 2 first (they fix most bunker shots on their own), then 4, then 3 tuned
against looked-up numbers, then 5. Shot results change: rerun the golden shots
and `tooling\net\check_determinism.ps1`, update the frozen copies, and rebuild
and republish the server module since content changed.
