# XP history for finding exploits (parked)

Owner, 2026-12-02: parked until wanted. Read
[networking rules](../networking_rules.md) ("Progress lasts") first.

## Why

`xp_award` rows are kept only until their dedupe key can no longer repeat (an
hour), then summed into monthly `xp_rollup` rows. That pays once and stores
little, but an exploit older than an hour shows only as a large monthly total:
no rate, no timing, no source.

## The idea

- **An hourly forensic rollup:** one row per golfer, skill, source and hour,
  kept about 12 months (data in `network.json`). Rates over time are what show
  an exploit (XP every hour for weeks, more shots than a round allows).
- **Rare sources kept raw longer:** shots and collectibles about 90 days, for
  per-event detail. High-rate sources (dap, item, movement) stay short.
- Later, if needed: a tool outside the module exporting old rollups to files.

## Cost (estimates, Maincloud table storage $1/GB/month)

An award row with its three indexes is about 250 bytes. An hourly rollup row
is a few per active hour: about 3k rows (~0.7 MB) a year for a player who
plays 2 hours a day, well under a cent a month; a 24/7 abuser about 24 rows a
day per source. Raw rows for 90 days would be about $0.03 a month per normal
player and about $1.40 per 24/7 dapper; the rollup gives most of the value
for a fraction of that. Measure real row rates before choosing keeps.
