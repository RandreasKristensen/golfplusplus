# Asset tool

One tool for the game's own art (owner, 2026-12-04): first 2D pixel art,
then the 3D models of things a golfer holds, drives or plays with. The
physical world is out of scope: terrain, trees, grass, water, backdrops
and courses keep the importer, `tooling/art/make_art.py` and the hole
editor.

Read [content rules](../content_rules.md) (all art drawn by code; flag
AI-made art), [rendering rules](../rendering_rules.md) (the camcorder,
tape and TV pipeline every asset is seen through) and
[development procedures](../development.md) (dependencies, tests) first.

## What it edits

- **2D, first**: the pixel icons in `assets/interface/icons/pixel/` (the
  skills' and the book's bookmarks, `src/game/pixel_icon.h`). Then move the
  effect shelf's art (`src/renderer/effect_icons.cpp`) and the key icons
  (`src/renderer/control_icons.h`) out of code into the same format, so the
  tool edits them too.
- **3D, second**: the props built from parts (`assets/world/props/*.json`,
  `src/renderer/prop_pieces.h`): the clubs (`club_iron`, `club_wood`,
  `club_putter`), the golf cart, the golf bag, the cigarette and beer can,
  and the wristwatch when it is made (`docs/todo/hud_cleanup.md`). The golf
  ball and the golfers' figures are drawn in code today; moving them into
  part lists is its own step.

## 2D

- A single HTML file with no dependencies, like `tooling/hole_editor/`: open
  an icon, paint its grid, change its size, its colours and what it shows
  (`about`).
- Shows each icon as the game does: at its real size and enlarged, on the
  book's paper (with the shadow) and on the HUD, and through a tape look;
  every icon of a set side by side (all the skills at once), as the
  2026-12-04 workshop sheet did.
- `ai_generated` is shown on every icon. Painting an AI-drawn icon over by
  hand asks whether it is now the owner's; the owner sets it false.
- Saves the JSON in the loader's format (`parse_pixel_icon_from_text`);
  the content tests load every file, so a broken save fails the tests.

## 3D

- Lists a prop's parts (cylinders, boxes, panels; their colours and tags)
  and its named points, edits them, and shows the model turning.
- The picture comes from the game's own renderer through
  `tooling/art/preview_prop/` (`golfpp-preview-prop`), so it matches the
  game: the tool writes the JSON and asks for new photographs. A live 3D
  view in the browser would need a library: flag it first.
- Checks the loader's rules as it goes (`parse_prop_from_text`): kinds,
  required points, sizes.

## Decide (owner)

- [ ] Whether the hub's furniture (benches, boards, cars, the bus) counts
      as world (left out) or as props (in).
- [ ] A live 3D view in the browser (a new tool-only dependency) or only
      the game's photographs.
- [ ] Whether the pixel font (`assets/interface/fonts/pixel_font.json`) is
      edited here too.
