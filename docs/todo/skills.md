# Skills: the level refactor

The plan for real skills and levels. The owner's list is in `docs/ideas.md`
("real skills and leveling system"); decisions taken from it and from the
owner on 2026-11-30 are below, open ones under "Decide first". Numbers marked
*proposed* are starting points for tuning, not decisions. Social daps are
implemented: `social` uses the standard curve, with `dap_xp`
paid to both online participants through progress rules, including the hub.
The tables and rules they stand on are built (`docs/networking_rules.md`
"Progress lasts").

This file is the design. Once "Decide first" is empty it is split into
build plans (section 15) and deleted.

## 1. What a skill takes now

- **A new skill** is one entry in `assets/play/progression/skills.json`: an
  id, an icon and a `curve`. No table, migration or code: a skill with no
  XP row reads 0 XP, level 1.
- **A curve** is integer XP thresholds in `curves.json`
  (`src/game/skill_catalog.h`). A curve never asks more XP for a level than
  the last shipped copy (`tests/fixtures/progression/shipped_curves.json`)
  unless the owner decides it.
- **Paying XP** goes through `progress_rules` (offline and on the server
  alike) and, online, `store_progress`: every award is an `xp_award` row with
  a key naming its event, so one event pays once. XP is 64-bit and never
  capped.
- **Retiring a skill** keeps it in `skills.json` with `retired: true`: its
  progress stays and shows, nothing pays into it any more.
- **Levels in shots**: a golfer's levels are every listed skill's
  (`skill_levels`), offline from the save and online from the server's rows
  (`golfer_of`); the shot event carries the levels it was played with, so
  replays agree after a level-up.
- **Collectibles** already carry a skill requirement and skill rewards
  (`course_world_collectible` in `src/game/course_world_definition.h`).

Gap: shot ability reads skills no one has yet. `club.<class>` and
`shape.<shape>` (`ability_for` in `src/game/shot_ability.cpp`) are not in
`skills.json`, so they read the top level (`golfer_top_level`).

## 2. Level design

- **Feel**: oldschool and weighty, like OSRS and WoW Classic, never retail:
  slow, permanent, no catch-up beyond rested XP (section 7).
- **The curve** stays the standard one in `curves.json` (99 at 1,000,000 XP).
- **Anything can be gated** by a skill level: courses, items, carts,
  abilities, techniques. A gate is data (skill id and level) beside the thing
  it gates. Most unlocks come by level 70; above it the rewards keep coming
  but each matters less and takes longer, as the shot keeps improving less.
  As in OSRS, a few of the best endgame gear and unlocks sit above 70.
- **Time to 99** is measured as focusing on that one skill: about 150 hours
  for each club skill to start with, about 200 for a shape skill and about
  300 for Strength. They share the one curve and differ in XP per shot.
- **Consistency grows to 99 with diminishing returns**: shot spread narrows
  every level, each level less than the last, and level 70 has about 90-92%
  of the narrowing from level 1 to 99 (today it narrows linearly). The
  curve's shape is data.
- **A beginner is really bad**: at level 1 nearly every ball is mishit or
  missed (section 8). Low early XP thresholds, and later quests, bring a
  golfer up to playable quickly; mishits stay common through the early
  levels, and training them away is part of the game.

## 3. The skills

Ids are forever once shipped.

| Group | Skills | What a level does |
|---|---|---|
| Clubs | `driver`, `woods`, `hybrids`, `mid_irons`, `short_irons`, `wedges` (PW-LW), `putter` | Consistency with that class, and a little distance |
| Shapes | `fade`, `draw`, `flop`, `punch`, `bunker`, `chip`, `pitch` | Accuracy of that shot only, never distance |
| Body | `strength` | Distance (section 13) |
| Body | `fitness` | Trained by walking; a longer sprint, and early on the quest for the cart |
| Body | `cart_driving` | Trained by driving well, on the paths; unlocks cart customisations |
| Vices | `vices`: smoking and drinking | Unlocks better and different smokes and drinks (section 10) |
| World | `exploration` | Trained by finding balls; unlocks items (`docs/todo/items.md`) |
| World | `social` | Trained by playing in a group |
| World | `caddying` | Trained by caddying; entering tournaments as a caddy, reading putts better, better rangefinders |

- **The club chain**: one two-way chain, driver - woods - hybrids - mid
  irons - short irons - wedges. A shot pays its own class full XP, the next
  class each way half and two away a quarter (data); the putter stands alone.
  Long irons go between hybrids and mid irons when they exist.
- **Irons** split as in real golf: long (2-4), mid (5-7) and short (8-9; the
  pitching wedge is a wedge). The bag has no long iron, so `long_irons` is
  not added until one exists. The club data (`assets/play/items/club/`)
  moves to these classes. A golfer good with a 9 is not a beginner with a 7.
- **Swing length** names a shot by its backswing as a share of a full one:
  up to 30% a chip, 30-65% a pitch, beyond that a full swing, which trains no
  skill of its own. Any club but the putter can chip (a putt from off the
  green is a putt). The bands are data. A short open-faced wedge is a flop
  and a short bunker shot a bunker shot, not a chip; a short punch is both. `shape.high` is read by shot ability
  today but is not a skill; `chip` and `pitch` are not detected yet.
- **Handedness**: the club and shape skills are kept per hand (short irons
  right-handed and left-handed are two sets of XP). Switching hands plays
  with the other hand's set, at level 1 the first time; switching back finds
  the first set as it was. Every other skill, Strength included, is shared.
  This replaces the 10% carried over in `docs/ideas.md`.
- **Golf Swing** is no longer a trained skill: the `golf_swing` skill and
  its XP go. It stays as an overall score derived from the club, shape and
  Strength levels (like OSRS's combat level), shown in the book. A golfer can
  have a poor swing and a good handicap. The best club and the best shape
  are weighted a little extra (owner), so a specialist scores above their
  average. *Proposed*: Golf Swing = 0.25 x Strength + 0.5 x clubs + 0.25 x
  shapes, where clubs = 0.7 x the mean club level + 0.3 x the best, and
  shapes the same; the current hand's levels, rounded down (1 to 99).
- **Smoking** goes into Vices: today's `smoking` XP moves to `vices`.
- **The driver** is unlocked by a quest (`docs/todo/quests.md`); until
  quests exist it is open to everyone.
- **Exploration** for now pays for the balls found around a course (the
  collectibles); later achievements for going places and other collectibles.
- **Handicap** and **Rep** are not skills: standings shown in the book.
- **The natural shot** is chosen when the character is made and cannot be
  changed for now; changing it is designed later. Today it is also a setting
  (`natural_shape` in `assets/interface/settings.json`); the setting goes.
- **A caddy** never shoots and does not change the player's shot: a golfer
  with a caddy earns x1.5 XP. Caddying XP is paid only to a golfer who
  signed up for the round as a caddy, never for just being in a group.
- **The caddy's job** is handling their player's things: fetching the bag,
  handing clubs, reading greens and wind, rangefinding. Voice chat is
  encouraged, but what a caddy finds is also told to the player in game:
  a rangefinder reading, a green read or the wind is "said" to them, so the
  player gets the caddy's information and help with clubs. Each of these
  actions pays Caddying XP, and so does each good shot the player hits
  after it; a bad shot pays the caddy nothing.
- **Fitness** sets how long a golfer can sprint: sprinting gets a limit
  (none today), and levels lengthen it. An early Fitness level opens the
  quest for the cart (`docs/todo/quests.md`), which opens cart driving.
- **Cart driving** levels unlock cart customisations (`docs/todo/items.md`).
  It trains while driving on paths, fairways and rough, with a multiplier
  that builds up to x2 while the golfer drives clean. It drops back to x1
  on heavy rough (the game's `heavy_rough`), a green, a bunker (even
  driving out again) or tipping the cart. Bad driving costs Rep only
  (section 12), never driving XP.
- **Exploration** levels unlock items planned in `docs/todo/items.md`.
- **Caddying** levels let a caddy sign up for tournaments that require one,
  read putts better, and use better rangefinders (`docs/todo/items.md`).
- **Offline** cannot train Social or caddying for now.

## 4. Shot XP

Every shot pays something; no shot pays nothing.

- **Skills a shot trains**: its club class (with the iron weights) and each
  shape it was. A shot training more skills pays more in total, each skill
  less: one skill 100%, two 150-170% (*proposed* 160%, 80% each), three 180%
  (60% each), four 200% (50% each). Data.
- **Strength** from every shot but a putt: a chip 50% of Strength's XP, a
  pitch 100%, a full swing 150%.
- **The outcome**, as progress against where the ball started: strokes
  gained, real golf's measure. Each distance and lie has an expected number
  of strokes to hole out (a real table, as content with its source in
  `tests/fixtures/reference/`); a shot gains the expected strokes before,
  less those after, less one. 300 m from 500 out onto the fairway gains
  strokes; a 20 m putt from 10 m that ends 10 m past loses a whole stroke.
  Water adds its penalty stroke. The worst outcome still pays the floor.
- **The strike**: how well the shot was hit (a topped driver pays less).
- **The landing** (owner, 2026-12-02): landing on the fairway or the green
  pays the shot's swing skills more. Strokes gained already pays for it,
  because the lie the ball ends in sets the expected strokes after the shot
  (the fairway's are lower than the rough's). The owner wants that to show:
  *proposed* an explicit bonus on top, x1.1 for a fairway found from the tee
  of a par 4 or 5 and x1.2 for a green found from off it, named in the XP
  drop. Never a bonus for a putt staying on the green.
- **Multipliers** (section 5): the course, conditions, a tournament, a
  caddy, the group, rested XP.

### Hole and round XP

Paid on top of shot XP, only in scored rounds on a course (not the range,
the practice ground or the hub's cups), from the same accepted event that
scores the card, so offline and the server give the same.

- **The hole's score** (owner, 2026-12-02): a holed hole pays each skill
  that hit a shot on it a share of that skill's XP on the hole. *Proposed*:
  bogey or worse 0, par 10%, birdie 25%, eagle 50%, albatross 100%, a hole
  in one 100% on top of the score it is. Never below 0: every shot already
  paid. A given-up hole pays nothing. Judged net (the hole's strokes
  received from the golfer's handicap) once handicaps exist, so a beginner's
  net par is rewarded; gross until then.
- **The round** (owner, 2026-12-02): a finished round pays by its net score
  against par: gross less the course handicap (section 12), so the same
  gross pays a worse handicap more. *Proposed*: 300 XP a hole played x
  clamp(1 + 0.05 x (par - net), 0.5, 2), split over the round's skills by
  their share of its shot XP; the group, tournament and rested multipliers
  apply. A given-up hole counts as net double bogey (WHS Rule 3.1, the most
  a hole counts for a handicap). A golfer with no handicap plays off 54,
  WHS's highest.
- **Sandbagging**: paying net invites keeping a handicap high. WHS's soft
  and hard caps (an index rises at most 5 strokes above its lowest in 365
  days) limit it; whether that is enough is for the owner.

The range and practice ground pay the base only. Good shots on a course pay
so much more that playing courses is clearly better, while the range stays
worth it early, before a player has multipliers.

Rare shots are not paid extra for being rare (owner, 2026-11-30): bunker,
flop, punch, fade and draw level slower in ordinary rounds because they are
played less, and are trained on purpose, on courses with more bunkers or at
the practice grounds (effective early on). A great shot with a lot at stake,
such as a bunker shot landing close in a tournament, pays a lot.

## 5. XP numbers (proposed)

Worked out against real data (2026-11-30): Broadie's PGA Tour expected
strokes (ShotLink, "Assessing golfer performance", 2012), R&A pace of play,
OSRS rates, WoW Classic rest. All *proposed*; the tables are data. Targets:
about 6k XP an hour at the start, about 180k for the best late stacks.

**Focused** training is the range or practice ground, as OSRS power
training: 120 balls an hour, one skill, base only. It sets the hours to 99
(150 clubs, about 190 shapes, 300 Strength). The range does not fade with
level; it falls behind the course on its own (a solo round is 1.15 times the
range at level 1, 3.5 at 50, 5.7 at 99) and stays the way to train rare
shots.

- **Base** for every club and shape skill, from its own level: 50 + 6 x
  (L - 1) / 98 (50 at 1, 56 at 99). No extra for rare shots.
- **Strength**: a third of the base, times chip 0.5, pitch 1, full 1.5, putt 0.
- **Range**: base x split share, nothing else.
- **Course**: base x 7 x split x outcome x strike x slope x conditions x
  tournament x stakes x caddy x group x rested x locked in.

| Multiplier | Proposed |
|---|---|
| On course | x7 |
| Split | 1/2/3/4 skills pay 100/80/60/50% each; club chain neighbours 50%, 25% on top |
| Outcome | clamp(1 + 2 x strokes gained, 0.25, cap), against the Tour table; the cap rises with level, 1.5 + 1.5 x c(L) (1.5 at level 1, 3 at 99), c being the mishit curve's share |
| Strike | a named mishit 0.5; a direction miss only 0.8; clean 1.0 to 1.5 by distance from the sweet spot; putts 1.0 |
| Slope | clamp(slope / 113, 0.75, 1.35) |
| Conditions | wind, rain, cold and night together, at most x1.5 |
| Tournament | x1.5 to every skill's XP (not a skill of its own); at least 4 entrants; entry in `docs/todo/tournaments.md` |
| Stakes | tournaments only: 1 + 0.5 x late x contention, at most x1.5 (late rises from hole 12 to 18; contention 1 within a stroke of the lead, 0.5 within 3) |
| Caddy | x1.5 (XP only; the caddy never touches the shot) |
| Group of 1-5 | 1.0, 1.1, 1.15, 1.2, 1.25 to all XP (owner), counting members who hit on the hole |
| Rested | x2, per skill (section 7), in tournaments too |
| Locked in | menthols: x1.05 to all XP but Vices for 10 minutes from the first drag; another refreshes it |

**Ability**: spread narrows as 1 - (1 - x)^2 with x = (L - 1) / 98 (91% by
level 70); mishit chance follows an S-curve centred on level 44.5.

| Level | 1 | 10 | 20 | 30 | 40 | 50 | 60 | 70 | 80 | 99 |
|---|---|---|---|---|---|---|---|---|---|---|
| Spread | x4.00 | 3.47 | 2.95 | 2.49 | 2.09 | 1.75 | 1.48 | 1.26 | 1.11 | 1.00 |
| Mishit chance | 90% | 88% | 83% | 73% | 57% | 38% | 23% | 13% | 9% | 6% |
| Outcome x strike, typical | 0.28 | 0.31 | 0.36 | 0.45 | 0.61 | 0.83 | 1.05 | 1.20 | 1.29 | 1.35 |

| Other skill | Pays at level 1 (rising with level like the base) |
|---|---|
| Fitness | 1 XP per 4.2 m on foot (about 1,900 a walked round) |
| Cart driving | 1 XP per 6 m on a path, fairway or rough above half top speed, times the clean-driving multiplier: +0.1 per 100 m clean, up to x2 at 1 km |
| Vices | cigarette 3 a drag and 7 when finished; beer 3 a sip and 5 when finished |
| Social | 300 per other player per hole finished together; a dap 25 once per pair a hole (hub: per 5 game minutes), else 1 |
| Caddying | Only when signed up as the player's caddy. 20% of the player's shot XP before the caddy multiplier, for shots that gain strokes (none for shots that lose them); and for each action once a shot: fetching the bag 15, handing a club 10, a rangefinder reading told 10, the wind told 10, a green read told 25 |
| Exploration | 150 a lost ball found |

Pace is about 10% faster than real golf: 48, 36, 30, 26 and 23 shots an hour
each for groups of 1 to 5.

## 6. Rates through the levels (proposed)

Hours to a level, focused on the range:

| | 10 | 20 | 30 | 50 | 70 | 99 |
|---|---|---|---|---|---|---|
| Club skill | 0.05 | 0.2 | 0.4 | 2.4 | 13 | 150 |
| Shape skill | 0.06 | 0.25 | 0.5 | 3.0 | 17 | 188 |
| Strength | 0.1 | 0.4 | 0.8 | 4.8 | 27 | 300 |

XP an hour over all golf skills:

| Level | Range | Solo round | Group of 4 | Best stack | Best stack, rested |
|---|---|---|---|---|---|
| 1 | 6,000 | 6,950 | 4,500 | - (no handicap) | - |
| 20 | 6,230 | 9,440 | 6,100 | 28k | 56k |
| 50 | 6,520 | 22,600 | 14,700 | 67k | 135k |
| 99 | 6,720 | 38,200 | 24,800 | 114k | 228k |

The best stack is a full group in a tournament with a caddy, average stakes,
slope 1.35 and weather 1.5. Every shot holed and pure with everything on is
about 800k and never happens.

With the owner's group multipliers a group earns less shot XP an hour than
a solo round, because it plays fewer shots (48 an hour alone, 23 in five):
x0.83 an hour for two, 0.72 three, 0.65 four, 0.60 five. Social XP is on
top. A group of four at level 1 is below the range.

The biggest single shot, a holed bunker shot, paid to the bunker skill: 1,260
XP ordinary at level 1 (to level 22), 1,340 at 50 (about a level), 1,410 at
99 (2% of a level); in the best tournament stack about 13 times that (L50 to
59). An ordinary hole-out is worth 10-15 minutes of that skill at any level;
the early jumps come from the cheap early curve, as in OSRS.

By ordinary solo rounds alone: putter about 115 hours to 99, Strength 170,
wedges 250, irons 300, driver 370, chip 640, pitch and woods 1,000, hybrids
1,350, bunker 1,700, punch, fade and draw 2,550, flop 5,100. Rare shots are
trained on the range or bunker-heavy courses.

A golfer mishits most shots (below about level 32) for about 30 minutes a
club on the range, or 1-3.5 hours of rounds a club.

## 7. Rested XP and focus skills

A golfer chooses one skill to focus on; rested XP is gained and spent only
in focus skills. Total level (the sum of every skill's level, the current
hand's club and shape skills) opens a second slot at 1,000, about level 48
in every skill. Changing focus empties the old skill's pool, so a golfer
spends it first. Each focus skill has its own pool in its own XP, as WoW
Classic does per character: it fills 5% of the skill's current level per 8
hours logged out in the clubhouse, a quarter of that elsewhere, up to 1.5
levels (at 99, the size of level 98 to 99), and doubles that skill's XP
until spent. Online it uses the server's
clock, offline the save's. Nothing shows the pool for now. It works in
tournaments (owner), so golfers come to a tournament rested.

## 8. Mishits

Mishits are very common early and trained away by the levels: fat, chunk,
thin, skull, top, shank, toe, push, pull, slice, hook, sky and whiff (a
whiff is a stroke, as in real golf). When one happens its word is written on
screen with the shot's distance number. The words and thresholds are data;
some need the physics to make them first.

## 9. The book and level-ups

A small book the golfer opens with an animation and holds in first person:

- **Left page**: average yardage of each club over its last ~100 shots,
  Handicap, Rep and Golf Swing, the best round ever, and the statistics
  (`docs/todo/statistics.md`), including the courses played, each with its
  best round, added only once played, like stamps in a passport.
- **Right page**: every skill's level.
- **The rules**: the rules of golf the game uses, and each game type's rules
  (scramble and others when added).
- **A level-up** drops in at the top right: `<level> <skill icon> LEVEL UP`.
- **XP drops** as in OSRS: one drop a shot with every paid skill's icon and
  the total XP split across them (three icons, 600 XP).

Built so far (`src/core/book_pages.h`, `src/core/book.h`): K opens and
shuts it, Q and E turn it, and with the right button held a click on a
bookmark (stacked down its right side) opens a chapter and on a page's
corner turns it, with a page sound. Its chapters: the golfer's details with
every skill's icon and level (tooltips with the XP), the statistics, the
passport's stamps and the best rounds, the achievements and every round
played. Every planned skill already has its icon
(`assets/interface/icons/pixel/`). Still to come: the clubs' yardages,
Handicap, Rep, Golf Swing as the derived score, the rules pages, the
level-up and the XP drops' new form, and drawing it held in the golfer's
hands rather than over the view.

**STICK** (owner, 2026-12-04): a title worn bare before the name (STICK
RANDREAS), earned by a golfer's first level 70 in a golf swing skill other
than Strength (the accuracy ones). Until those skills exist it is earned at
Golf Swing level 50 (`golf_swing_50` in `achievements.json`). Once they do,
list them in its `skills` and raise `at_least` to 70; achievements are kept,
so whoever earned it at 50 keeps it.

## 10. Vices, consumables and the hub shop

Smoking and drinking are one skill. Its levels unlock better and different
smokes and drinks with different effects.

- **A consumable type** is data: its look, the length of a use's animation,
  uses per item (a beer 5 sips, a cigarette 7 drags), items per pack, the
  effect, XP per use and the price. A type can instead be one long use held
  down, paying XP for as long as it is held; a vape could have many uses,
  more and thicker smoke and less XP.
- **Menthols**, free like the others and gated at Vices level 30, give the
  effect "Locked in": +5% XP while it lasts. A golfer chooses them or plain
  cigarettes.
- **AFK training is fine**: sitting and smoking to train the skill is allowed.
- **A shop keeper in the hub** hands out smokes and drinks, free for now. To
  start, only the cigarette and beer that exist today, with their current
  effects, now with a number of uses each.
- **Carrying is limited**: a golfer carries 5 packs of cigarettes and 3
  beers by default, so they run out on a round and the golfer goes back to
  stock up. Bigger bags hold more (`docs/todo/gear.md`).

## 11. Unlocks and NPC shops

Skills unlock things through NPCs with shops, each holding the unlock table
for its skills. The first version gates only items that already exist; a
later plan adds many items behind each skill. Every item and its gate is
listed in `docs/todo/items.md`.

## 12. Reputation and handicap

- **Rep** is global. It is lost for bad golf etiquette: bad cart driving
  (tipping carts, driving on a green or in a bunker; the only cost of bad
  driving), a trolley on a green or between a green and its
  bunkers, not repairing divots and pitch marks. Courses can require a Rep
  to enter, so a golfer can lock themselves out by behaving badly. Divots and
  pitch marks do not exist in the game yet.
- **Handicap** is the real World Handicap System. Its Course Rating and
  Slope are ours, computed for every course from what it is, as the real
  USGA Course Rating System does: length, par, bunkers and water,
  elevation, green speed, rough length and other obstacles. As in real
  golf (WHS Rule 2.1), a round counts only when played with at least one
  other person, a group member or a caddy, who can attest it; at most 5
  holes of 18 (2 of 9) may be played alone. A solo online round does not
  count.
- **Offline** is a separate playthrough: every skill, the handicap and Rep
  are its own, and online play never touches them. A golfer can get a
  handicap offline, playing alone; since no one else is there, solo rounds
  count offline (a departure from WHS Rule 2.1, to be named in code).

## 13. Strength

A simple first version exists: `strength` is a skill (standard curve, generic
icon) and every scored shot pays it exactly Golf Swing's XP (`shot_xp` in
`rewards.json` lists both; see the gameplay rules). Lone righting at level 30
is still to build (`docs/todo/cart_fixes.md` part 6). This section is the full plan that
version is later reworked into.

- Strength levels from every shot but a putt, by swing length (section 4).
- Strength gives distance; the club skill gives consistency and a little
  distance; the shape skill gives accuracy only.
- **Distance shares**: a golfer's distance is 60% Strength, 25% the club
  and shot skill levels and 15% gear (less for early bad gear, a little more
  for endgame gear).
- **Consistency and accuracy** come only from the skill levels and gear;
  Strength gives none and costs a little: a shot's spread is the club's
  spread times the shape's (on a shaped shot) times Strength's (owner).
  *Proposed*: Strength's spread rises from x1.00 at level 1 to x1.05 at
  99 (data), which the club skill more than makes up.
- Standing a tipped cart back up takes two players (`docs/todo/cart_fixes.md`);
  from Strength level 60 one golfer can do it alone, which is also the only
  way to right a cart offline.

## 14. The refactor

1. `ability_for`'s ids and `skills.json` become one list, checked at load
   like the reward skills.
2. Add the skills to `skills.json`. `golfer_of` and `my_golfer` then fill
   their levels from XP, and the shot event already carries them.
3. Shot XP (section 4) as reward rules in `rewards.json`, paid through
   `progress_rules`, so offline and the server give the same.
4. The book and level-up (section 9).

Tests: a retired skill loading, a curve change against old XP, a level-up
shot replayed by a client, the award sum against `golfer_skill`.

## 15. The build plans this becomes

| Plan | Contents | After |
|---|---|---|
| `skills.md` | The skill list, per-hand sets, chip and pitch, the consistency curve, Golf Swing | - |
| `shot_xp.md` | Strokes gained, strike, the split, multipliers, rested XP | `skills.md` |
| `mishits.md` | Mishit words and frequency by level | `skills.md` |
| `skill_book.md` | The book, its rules pages, the level-up | `hud_cleanup.md` (owns `hud_overlay.cpp`) |
| `hub_shop.md` | The shop keeper, consumable types, uses, packs and carry slots, the Vices skill | - |
| `skill_unlocks.md` | NPC unlock tables for existing items | `hub_shop.md` |
| `items.md` (exists) | Every item, what unlocks it and at which level | - |
| `gear.md` (exists) | Bags, carry capacity, club tiers | `hub_shop.md` |
| `course_care.md` | Divots, pitch marks, bunker raking | - |
| `reputation.md` | Rep and course entry | `course_care.md`, `cart_fixes.md` |
| `handicap.md` | WHS, course rating and slope from the importer | `global_course_pipeline.md` |
| `tournaments.md` (exists) | Tournaments, their entry and XP multipliers | `handicap.md`, `reputation.md` |
| `caddying.md` | Signing up as a caddy, the caddy's actions, telling the player | `tournaments.md` for required caddies |

## Decide first (owner)

Answered in the conversation, then folded into the sections above.

- [ ] **Landing bonus** (section 4, proposed): explicit on top of strokes
  gained, or strokes gained alone with the lie named in the XP drop.
- [ ] **Hole and round XP** (section 4, proposed): the shares and amounts;
  net or gross; whether a solo online round (which never counts for the
  handicap) still pays round XP; how hole strokes received are found per
  hole when courses carry no stroke index (from the importer?).
- [ ] **Groups earn less an hour** (section 6): with 1.1-1.25 a group of
  four makes about 0.65 of a solo round's shot XP an hour. Kept (Social
  makes up some), or the multipliers raised?
- [ ] **Golf Swing formula** (section 3, proposed): the 25/50/25 split of
  Strength, clubs and shapes, and the 30% weight on the best club and shape.
- [ ] **Strength's spread** (section 13, proposed): x1.05 at level 99.
- [ ] **Caddy XP numbers** (section 5, proposed): the action amounts, and
  what counts as a good shot (gaining strokes, proposed).
- [ ] **How a caddy's word reaches the player**: a speech bubble, the
  distance number style, a line in the book, a sound; and which reads a
  caddy can pass on that a player cannot get alone (the green read?).
- [ ] **Clean driving** (section 3, proposed): how fast the x2 builds (1 km
  proposed), and whether driving onto a tee box or into trees also resets it.
- [ ] **Offline handicap** (section 12): solo rounds counting offline.
- [ ] **Focus slots** beyond the second.
- [ ] **The level-up's sound.**
- [ ] **Unlocks**: the items and their gates (`docs/todo/items.md`), and
  who the NPCs are.
- [ ] **Above 70**: which endgame gear and unlocks sit above 70; whether
  XP past 99, total level and hiscores matter.
- [ ] **Rep**: how much each offence costs; witnessed only, with more loss
  the more people see; how it is earned back; the tiers and what each opens.
- [ ] **The golf card** (`docs/todo/quests.md`).
- [ ] **Social**: what its levels do.
- [ ] **Fitness**: how long a sprint lasts at level 1 and 99, and how it
  recovers.
- [ ] **Extras**: rare drops (a lost vintage club in the rough), long
  goals (an exclusive membership, a better cart), an ironman mode.

## Gaps (not owner questions)

- **Tournaments** do not exist; the tournament and stakes multipliers, and
  entry requirements, wait for `docs/todo/tournaments.md`.
- **Mishits** the physics cannot make yet (whiff, shank, sky and others)
  need it first; mapping the game's lies to the expected-strokes table's
  (tee, fairway, rough, sand, recovery, green).
- **Slope** for the course multiplier comes from the handicap work, which
  needs green speed and rough length per course (not yet data).
- **Swing length bands** read the backswing, which `docs/todo/power_bar.md`
  may redesign.
- **Award rows**: about eight `xp_award` rows a shot online
  (rolled up within the hour, networking rules "Progress lasts").
