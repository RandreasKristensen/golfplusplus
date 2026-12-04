# Statistics and achievements: what is left

Built (2026-12-04): statistics offline and online, achievements and titles
(chosen on the settings' TITLE tile, shown on name tags), the round history,
and the book that shows them (`docs/code_map.md`, `docs/networking_rules.md`).
Read [networking rules](../networking_rules.md) and
[gameplay rules](../gameplay_rules.md) first.

## Decide (owner)

- [ ] Titles for the achievements that have none yet (`assets/play/progression/achievements.json`,
  `"title"`; the words are `title.<id>` in `en.json`, quotes in the words where wanted).
- [ ] Whether other golfers can see a golfer's statistics (titles they see).
- [ ] Statistics per course beyond holes, rounds and the best round.
- [ ] More statistics: putts a round, fairway and green misses left and right,
  lightning strikes.
- [ ] Whether a scored hole holed without a booking (none today) should go in
  the history.

## Known gaps

- Hours played counts when a session ends; a server stopped without its
  connections closing loses the sessions it had open.
- The history keeps no par: a round shows its gross strokes only.
