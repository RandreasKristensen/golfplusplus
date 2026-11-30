# Figures, cart and headcovers: one redesign

The owner finds the golfer figure and the cart the worst-looking models in the
game, and the bag's headcovers ugly (`docs/ideas.md`, 2026-11-30). Wanted: all
three redesigned in one design language that keeps their crude, toy-like charm
but sits in the same world as the code-grown courses, trees and reflections.
Each covered club gets its own choice of headcover, and the bag gets three
attachment slots (a stroke counter, a birdie squeaky bird, a towel), all seen by
everyone online. Read [rendering rules](../rendering_rules.md),
[content rules](../content_rules.md) and [networking rules](../networking_rules.md)
first; [gameplay rules](../gameplay_rules.md) too if a seat, door or solid moves.

## Orchestration

One Opus orchestrator owns this file. Nothing is built before the owner
answers the questions in each part and approves the art direction (part 1).
Every model is shown to the owner as lineup photographs (part 2) before it is
wired in, and again when done. Give the parts to Sonnet implementers (one
writer at a time in its tree; read-only reviewers alongside), review every diff
against AGENTS.md and run the checks. When built, delete this file.

## Running in parallel with other todos

Runs in its own worktree only if the owner allows worktrees for the run; the
owner creates and merges it; the orchestrator does not commit, branch or merge.

- Owns: `src/renderer/remote_avatar_batch.*`, `lying_body.*`, the figure's
  colours in `lighting.json`'s `figures`, the cover parts of
  `assets/world/props/golf_bag.json`, `src/renderer/bag_batch.*`,
  `src/core/render_gear.*`, `tooling/art/preview_prop/`, the new `garment`,
  `headcover` and `bag_attachment` kinds in `src/game/prop_loader.*` and
  `model_kinds.*`.
- Shared: `assets/world/props/golf_cart.json` and `src/renderer/cart_batch.*`
  with `cart_fixes.md` (build the cart after its model changes land);
  `dap_pose.*` with `dap_prompt.md` (the dap's overlapping arm pipes are the
  figure's limbs: fix them here once, then the dap uses them); `protocol_version`
  and the bindings (bump last, after bringing the tree up to date with `main`),
  `current_save_version`, `assets/interface/settings.json`, `src/game/loadout.*`,
  `src/game/item_catalog.*`, the club items, the server's `player_loadout` row.

## 1. Art direction: crude in count, true in measure

Why the trees look right and the figure does not: the trees are few rules taken
from real ones (space colonization, the pipe model, real twig colours), lit and
hazed by the one path. The figure is eleven guessed primitives, the cart a
stack of boxes. The crudeness is the charm and stays; what goes is the guessing.
Proposed rules, to approve and then write into the rendering rules as the art
direction for every code-drawn model (the design guidelines asked for in
`ideas.md`):

- **Few chunky shapes.** Only the canonical meshes (cylinder, sphere, quad;
  boxes and panels from them). No textures, skinning or smooth subdivision.
  Parts may be blunt and oversized; held things stay larger than life
  (`figure_prop_scale`).
- **True measurements.** Sizes, proportions and joint positions come from real
  references (adult anthropometry; a late-1980s two-seat golf cart, no brand
  names in files or text), looked up and cited beside the data, as the trees
  cite theirs. Crude means few parts, never wrong sizes.
- **Joints meet.** Limbs are capsules (a cylinder with a sphere at each joint),
  so elbows, knees and shoulders read as one limb; no part pokes out through
  another. If a design needs a shape the meshes cannot make, propose the
  smallest addition to `src/renderer/prop_pieces.h` first.
- **Silhouette and colour blocks first.** Judged at the distances players see
  each other (5, 20, 60 m) through the camcorder and tape, never close up in a
  clean render. Detail below a few scene pixels at those distances is cut, as
  the trees' error bound cuts theirs.
- **Period colours, worn by the world.** Colours from 1989 golf (polo shirts,
  pleated slacks, faded fibreglass, cream canopies), checked at every palette
  key and at night like the other palette colours. Wear (sun fade, grass on the
  lower parts, scuffs) is fixed per instance by a hash of its id, as a tree's
  tint is: never per frame, never random at draw time.
- **One light, one world.** Everything through the prop or marker instances,
  casting shadows and seen in reflections; no model gets its own shader.

Ask the owner: these rules as written? Live in the rendering rules or in their
own `docs/art_direction.md` (with UI and game-design guidelines from `ideas.md`
to follow)? Any reference pictures or games whose look they want?

### Built ready for cosmetics

Later cosmetics (clothes, club looks, bags, bag attachments, cart trinkets
such as a mirror pendant) are not built here, but this redesign builds the
hooks they need, so every one later is files, never code. What exists:
items with a model (`item_catalog.h`, `base` variants), the `loadout` slots
replicated in the server's `player_loadout` row, `trinket` items at the
cart model's `mounts`. What this todo adds:

- **The figure is a body of segments.** Every pose (standing, crouch, seated,
  swing, dap, lying) yields one frame per segment (head, torso, pelvis, upper
  and lower arms and legs, hands, feet). The body and every garment are parts
  in a segment's frame, so a garment follows every pose with no pose code of
  its own. Garments are prop files of a new `garment` kind with a slot (head,
  top, bottom, shoes, gloves) that replaces the body's parts in that slot.
- **Mounts on everything that carries a cosmetic.** Each covered club's head
  (part 5), the bag's three attachment mounts (part 6), and the cart more
  (mirror, dash, canopy edge, rear bumper), each with an envelope box: a cosmetic stays inside its
  mount's envelope, so nothing pokes through (the "joints meet" rule) and
  nothing grows a silhouette the lineup has not seen.
- **Looks never touch play.** A cosmetic is a model only: it never changes a
  solid, seat, door, mount used by play, or a club's numbers. A club look is a
  club item's `base` with another model; a different club is its own item with
  its own stats. Solids belong to the item, never to its cosmetic model.
- **Readability stays.** Shirt tint and the group cap are how players tell
  each other apart. Garments name paint slots (`favourite`, `group`) that the
  owner's colour and the group colour fill, as `gear_paint` paints the bag
  today, so no outfit hides who someone is.
- **Swinging things are presentation.** A pendant or a strap moves as a pure
  function of its holder's replicated motion and the clock (as falling leaves
  are of a tree), never stepped by frame `dt`, never a solid.
- **Every cosmetic passes the same gate.** A content test per cosmetic: inside
  its envelope in every pose, within its slot's instance budget (the crowd's
  cost), colours passing the palette checks; and the lineup photographs it on
  the figure, bag or cart before it ships.

Ask the owner: these slots and mount names?

## 2. The lineup

Extend `tooling/art/preview_prop/` to photograph one sheet: the figure
(standing, crouched, seated at the wheel, addressing, lying), the cart with two
seated figures and both bags mounted, the bag with covers, beside a tree and a
hub car for scale; at noon, dusk and night; at 5, 20 and 60 m through the whole
scene → camcorder → tape → TV pipeline; and once in a water reflection. It is
the before/after for this todo and the standing check for any later model.

## 3. The figure

**Today:** C++ constants in `remote_avatar_batch.cpp` (proportions, cap,
limbs), posed there, in `lying_body.cpp` and `dap_pose.cpp`. Move its
proportions, segments and colours into a prop file (a posed `kind`, its parts
in segment frames as data; see "Built ready for cosmetics") so the art
iterates in data and the preview photographs it; the poses stay code and
produce the segment frames.

Ask the owner: cap kept (it carries the group colour, a readability reason to
keep it)? Visor, hair, belt, gloves, hands as blobs? Body variety between
players, or one body? Outfit era?

Keep: the shirt tint per player, the group cap colours, every pose (standing,
crouch, seated, swing, held props, dap, lying), the "one animation" tests, and
the crowd's cost: count the instances per figure today and stay within it or
state the new total for forty players.

**Tests:** a projected placement test per pose (head up, feet on the ground,
hands on the grip and wheel, a wrong sign fails); no limb's end outside its
joint spheres; the lying figure inside its body box as now.

## 4. The cart

**Today:** `golf_cart.json`, twelve boxes and cylinders; wheels in
`cart_batch.cpp`.

Ask the owner: the era and shape (rounded 1980s fibreglass two-seater?),
bumpers, dash, bag well, windscreen, roof shape; the favourite-colour paint
keeps painting the body?

Seats, doors, the steering wheel, bag mounts and the solid box are gameplay
(`cart_seats.h` is shared with the server). Keep them unless the real
measurements say otherwise; if they move, change `cart_seats.h`, the server
and their tests together, coordinated with `cart_fixes.md`.

**Tests:** seated figures' hands on the wheel and hips on the seat, projected;
the rolled cart's lowest point and bag mounts still where the existing tests
put them.

## 5. The headcovers: one per club

**Today:** four fixed covers drawn as parts of the bag model (`golf_bag.json`:
cylinders, bands and spheres coloured `cover` / `cover_band`), not tied to any
club.

Owner decisions (2026-11-30): headcovers are their own thing, separate from
bag attachments (part 6), and each club that takes a cover wears its own
choice. No iron covers. A cover is not drawn while its club is in hand.
Covers are picked in the settings menu for now; the choice must be easy to
move elsewhere later (at the bag, say).

- **Which clubs take one is data.** A club item names the cover it takes by
  head shape (`wood`, `hybrid`, `blade_putter`, `mallet_putter`, as real
  covers differ); a club without one is bare. Today's bag: the driver, the
  fairway woods, the hybrid and the putter. Irons never take one.
- **Each cover sits on its club.** The covers come off the bag model and are
  drawn on each covered club's head where it stands in the bag. While that
  club is in hand, neither the club in the bag nor its cover is drawn.
- **Designs are items.** Cover designs are files of a new `headcover` kind
  (model and name), each naming the head shapes it fits; "none" is a choice
  too. Ask the owner which designs ship first (ideas: an 8-ball, animals) and
  whether one keeps today's look; designs follow part 1. If one needs
  something the shapes cannot make (the 8-ball's number), propose the smallest
  addition to the prop pieces first.
- **The choice: club to design.** A map from club to cover design, saved
  offline with the save. Picked per club in the settings menu for now, through
  one game-side action (set a club's cover) that both refuses what is invalid
  and is all the menu calls, so a later picker at the bag calls the same action
  with no change to the rules, save or server. Online it is replicated so others see every cover; this replaces
  the single golfer-row field approved earlier. Store it as one row per covered
  club or a field on the loadout row, whichever the networking rules'
  one-truth rule fits, set by a reducer that refuses an unknown design, a club
  the player does not carry, or a design that does not fit that club's head.
  Protocol bump, regenerated bindings, save version bump.
- Every bag shows its owner's covers: on a back, set down, on a cart, lying
  beside a knocked-out golfer.

**Tests:** the choices save and load; an unknown design fails loudly; a design
on a club whose head it does not fit is refused offline and by the server;
a remote golfer's choice for one club reaches that club's head on their drawn
bag (projected, the right club); taking the club out draws no cover for it;
an iron takes no cover.

## 6. Bag attachments: three slots

Owner decisions (2026-11-30): a bag carries up to three attachments in three
slots, separate from the covers. Real golfers clip things to their bag; the
first three are a stroke counter, a squeaky bird that squeaks on a birdie and
a towel. Any attachment fits any slot, but one item fills one slot at most:
two of the same need two owned copies. Nothing is owned today (everything is
unlocked), so for now each attachment is on a bag at most once; the check is
written against how many the player has, one each today, so owning items
later changes only that count.

- **Three mounts on the bag model** (for example the strap ring, the side of
  the top cuff, the pocket zip; ask the owner), all fitting every attachment,
  each with an envelope box per
  part 1. Attachments are items of a new `bag_attachment` kind; the loadout
  gains `bag_attachments` (mount to item), saved offline and in the server's
  `player_loadout` row like `cart_mounts`, so others see them. Protocol and
  save version bumps.
- **What an attachment does is data, and presentation only.** It may read the
  game and react: the stroke counter shows the owner's strokes on the hole as
  a physical clip (beads or a dial, real ones are both) from the ball row's
  `stroke_count`; the bird squeezes and squeaks when its owner holes out one
  under par, its start time from the hole-out's server row so everyone sees
  and hears it alike (rendering rules, "one animation"). The trigger, sound
  and animation tag are in the item file. It never changes a shot, a score or
  a solid.
- **Dangles swing.** A clip on a ring swings as a pure function of the bag's
  replicated motion and the clock, as part 1 says.
- **The towel** hangs from its slot and swings like any dangle; presentation
  only.
- Picked in the settings menu beside the covers, through the same kind of
  single game-side action, so it can move later.

**Tests:** the loadout's `bag_attachments` load, save and replicate; an item
in a mount the bag lacks fails loudly; the same attachment in two slots is
refused offline and by the server, while any attachment in any slot is kept; the counter's reading follows the
stroke count; the bird's squeak and squeeze start at the hole-out row's time
for me and an onlooker; each attachment stays inside its envelope on the bag
on a back, set down, on a cart and lying.

## Checks

The test triad from AGENTS.md, the shipped content tests (palette checks), the
online check against a fresh local database, and the lineup sheet before and
after in the final report.
