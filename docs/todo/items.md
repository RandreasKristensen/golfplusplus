# Items

Every item and what unlocks it (owner, 2026-11-30). Nothing is built until
the owner has answered "Decide first". Skills and gates are in
`docs/todo/skills.md`; bags and club tiers in `docs/todo/gear.md`; quests in
`docs/todo/quests.md`. Read [gameplay rules](../gameplay_rules.md) and
[content rules](../content_rules.md) first.

A gate is data beside the item: a skill and a level, or a quest. Most items
unlock by level 70; a few of the best endgame items sit higher. Levels below
marked *proposed* are starting points for the owner to change.

## Items today

All are in `assets/play/items/` and open to everyone.

| Item | Unlocked by (*proposed*) |
|---|---|
| 7-iron, 9-iron, sand wedge, putter | A new golfer's set (`docs/ideas.md`) |
| 8-iron | Short irons 5 |
| 6-iron | Mid irons 5 |
| Pitching wedge | Wedges 5 |
| 5-iron | Mid irons 15 |
| Gap wedge | Wedges 15 |
| Lob wedge | Wedges 30 |
| 4-hybrid | Hybrids 10 (trained at half rate by mid irons) |
| 5-wood | Woods 10 (trained at half rate by the hybrid) |
| 3-wood | Woods 20 |
| Driver | The driver quest |
| Golf bag | Start |
| Golf cart | The cart quest, opened by an early Fitness level |
| Cigarette, beer | Start (Vices 1), from the hub shop keeper |
| Rangefinder | Start, at its lowest tier (below) |

## Caddying: rangefinders

Today's rangefinder (`src/game/rangefinder.h`) shows distance, height,
plays-like (slope) and wind, and `owns_rangefinder` is always true. It
splits into tiers, each a separate item, unlocked by Caddying:

| Tier | Shows | Caddying (*proposed*) |
|---|---|---|
| 1 | Distance only | 1 |
| 2 | Distance and height | 20 |
| 3 | Distance and wind | 35 |
| 4 | Distance, height and wind | 50 |
| 5 | All of those and a plays-like number | 70 |

Real lasers' plays-like number accounts for slope, and some for temperature
and altitude; whether ours adds wind is a departure for the owner.

Caddying also reads putts better: the green read (crouching) gets clearer
with the level.

## Vices: smokes and drinks

| Item | Unlocked by |
|---|---|
| Cigarette, beer | Vices 1 |
| Menthols ("Locked in", +5% XP) | Vices 30 |

## Cart driving: cart customisations

Cart driving levels unlock customisations. The cart already has mounts for
trinkets (`cart_mounts` in `src/game/loadout.h`); `docs/ideas.md` adds
cosmetics in the rear-view mirror.

## Balls (owner, 2026-12-02)

Balls become consumable items with stats, and much of what makes a ball
easy to find (above all at night) is unlocked by progression or quests.
Real balls differ the same way: distance and spin (gear's share,
`docs/todo/gear.md`), high-visibility colours, and night balls that glow or
light up.

- **Stats** as data through `effective_value`: distance and spin, colour
  and visibility, glowing in the dark, trackable (shown on the map, which
  today shows every ball).
- **The base ball** is a little more visible than today: it takes some
  priority in the view as the flag does, but less. The rendering rule "the
  ball, cup and flag stay readable at every time of day" (rendering rules)
  sets the floor no ball stat may go below; changing that floor, or taking
  the ball off the map for balls that are not trackable, is a departure for
  the owner, named in data.
- **Consumable**: a ball lost in water or out of bounds is gone, and the bag
  carries a number of balls (`docs/todo/gear.md`). Exploration's found balls
  (the collectibles) could be balls the golfer keeps.

## Exploration

Exploration levels unlock items, not yet planned.

## Decide first (owner)

- [ ] **Clubs**: the starting set and each club's gate (table above).
- [ ] **Rangefinder tiers**: their levels, and whether the top plays-like
  number includes wind.
- [ ] **Putt reading**: what reads better with Caddying (more of the slope
  shown, further from the ball, clearer arrows).
- [ ] **Cart customisations**: which ones (paint, seat covers, trinkets,
  mirror cosmetics, a faster cart) and their levels.
- [ ] **Balls**: the stats and their gates (skill levels or quests); how
  visible the base ball is, and whether it stays on the map; how many a bag
  holds and where more come from; what happens with none left (real golf:
  borrow one from the group); whether others see my ball's glow.
- [ ] **Exploration items**: which ones (a ball retriever for balls in
  water, rare finds such as a lost vintage club).
- [ ] **Endgame items above 70**: which items, and their levels.
- [ ] **Later smokes and drinks** for Vices, and their effects.
