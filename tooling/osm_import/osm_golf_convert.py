#!/usr/bin/env python3
"""
osm_golf_convert.py — Convert OSM golf course data to hole JSON files.

Searches OpenStreetMap via the Overpass API and outputs one hole JSON file
per hole, plus a course JSON manifest, matching the golf++ schema.

Usage:
  python osm_golf_convert.py "Aarhus Golf Klub"
  python osm_golf_convert.py --name "Skandinavisk Golf Center"
  python osm_golf_convert.py --id R123456          # OSM relation ID
  python osm_golf_convert.py --lat 56.19 --lon 10.19  # nearest course
  python osm_golf_convert.py --id R123456 -o some/other/courses  # writes some/other/courses/<course id>/

Requirements: pip install requests (optional; falls back to Python stdlib)
"""

import argparse
import hashlib
import importlib
import json
import math
import random
import re
import sys
import time
import unicodedata
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

try:
    import requests
except ImportError:
    requests = None

import osm_audit
import osm_bus_stop
import osm_cache
import osm_cart_paths
import osm_checks
import osm_dhm
import osm_elevation
import osm_outline
import osm_ground
import osm_publish
import verify_osm_import

# overpass-api.de is the reference instance and is tried first. The mirrors are
# full-planet instances from the OSM wiki's list, used when the primary is
# overloaded — which it regularly is for a query this size. Mirrors get a short
# timeout so a dead one costs seconds rather than minutes, and any mirror that
# times out is dropped for the rest of the run. Override with --overpass.
OVERPASS_INSTANCES = [
    "https://overpass-api.de/api/interpreter",
    "https://overpass.kumi.systems/api/interpreter",
    "https://maps.mail.ru/osm/tools/overpass/api/interpreter",
]
OVERPASS_PRIMARY_TIMEOUT = 180
# Mirrors do real work whenever the primary is overloaded, so they need room to
# answer a course-sized query. A mirror that is genuinely down costs this once,
# because the first failure takes it out of the rotation for the run.
OVERPASS_MIRROR_TIMEOUT = 60

# Politeness limits. Overpass and Nominatim are volunteer-funded services; both
# publish usage policies asking for an identifying User-Agent, about one request
# per second, and caching instead of repeat fetches. See tooling/README.md.
OVERPASS_MIN_INTERVAL = 2.0
NOMINATIM_MIN_INTERVAL = 1.2
MAX_OVERPASS_REQUESTS = 40
_LAST_CALL: dict[str, float] = {}
_OVERPASS_REQUESTS = 0
# Mirrors that timed out once are skipped for the rest of the run. A dead
# mirror otherwise costs its full timeout on every single retry round.
_DEAD_INSTANCES: set[str] = set()
NOMINATIM_URL = "https://nominatim.openstreetmap.org/search"

_HEADERS = {"User-Agent": "osm_golf_convert/1.0 (golf course converter; github.com/RandreasKristensen)"}
EARTH_METERS_PER_DEGREE_LAT = 111_320.0
DEFAULT_CONFIG = {
    "tree": {
        "trunk_radius": 0.65,
        "trunk_height": 5.0,
        "leaf_radius": 3.0,
        "leaf_height": 6.0,
        "max_per_hole": 200,
        # Trees, woods and scrub this far outside the course boundary are
        # fetched too: a hole's edge is often the boundary.
        "outside_reach_m": 80.0,
        # Trees reach a hole up to this far from its line of play.
        "max_distance_from_line_m": 95.0,
        # A wood gets one tree per this many square metres.
        "wood_m2_per_tree": 150.0,
        # Without aerial heights, mapped scrub is planted with bushes this
        # big, one per this many square metres; a hole keeps its nearest
        # `max_bushes_per_hole`.
        "scrub_m2_per_bush": 12.0,
        "bush_radius": 1.2,
        "bush_height": 1.5,
        "max_bushes_per_hole": 300,
    },
    # barrier=fence ways become course-world fences: poles at their nodes,
    # more where a stretch is long, a net between each pair.
    "fence": {
        "outside_reach_m": 30.0,
        "max_pole_spacing_m": 10.0,
        # Heights for a fence with no height tag: one along a driving range
        # (within driving_range_reach_m of it) is the tall ball-stop net.
        "default_height_m": 1.5,
        "driving_range_height_m": 12.0,
        "driving_range_reach_m": 15.0,
    },
    # Where the club's bus parks (osm_bus_stop.py). Owner brief: an OSM car
    # park, else a service road, inside or touching the course (within reach_m
    # of its boundary), nearest the first tee, at least the bus's length clear
    # of play (every hole's zones and its line of play across its rough),
    # solids and cart paths, and beside or behind the first tee before ahead
    # of it (within ahead_degrees of its way).
    "bus_stop": {
        "reach_m": 40.0,
        "ahead_degrees": 90.0,
        "clearance_bus_lengths": 1.0,
        "step_meters": 2.0,
        "max_candidates": 4000,
    },
    "hole": {
        "fallback_width": 20.0,
        "fallback_rough_width": 32.0,
        "rough_width_multiplier": 1.55,
    },
    "world": {
        "hole_start_interaction_radius": 4.0,
        "shortcut_width": 2.0,
        "max_shortcut_length": 180.0,
        "max_path_distance_from_holes": 75.0,
        "fairway_avoidance_clearance": 8.0,
        "fallback_road_extra_offset": 8.0,
        "max_shortcut_count": 12,
    },
    # The course's one cart path network (osm_cart_paths.py): OSM's paths
    # where it maps them, the aerial photos' where it does not, else made
    # along one side of each hole; costs are per metre, rough 1.
    "cart_paths": {
        # Brauer, "Cart path design", Golf Course Industry (Design
        # Conceptions); golfnewsstoriesonline.com (Q: How do we design cart
        # paths?): paths 8 ft wide (at least 7); 40-60 ft (12.2-18.3 m) from
        # the fairway, 40 ft behind to 60 ft beside the green (12.2-18.3 m),
        # 25-40 ft from the tee (7.6-12.2 m). A path keeps at least the first
        # of each pair and runs inside the pair where it can (outside it costs
        # `outside_band` more). Bunkers and water are kept `hazard` clear, as
        # far as smoothing (`smooth_meters`) can draw a curve in past its route.
        # Owner decision: paths are 3 m wide (about 10 ft), wider than the
        # 8 ft reference, so a cart has room either side.
        "width_meters": 3.0,
        "clearance_meters": {
            "fairway": [12.2, 18.3],
            "green": [12.2, 18.3],
            "tee": [7.6, 12.2],
            "hazard": 4.0,
        },
        # The game's tee box (tuning tee_box, 9.6 x 6.4 m) reaches this far
        # from its tee: kept clear like a mapped tee.
        "tee_pad_radius_meters": 5.8,
        "cell_meters": 2.0,
        "margin_meters": 60.0,
        "window_meters": 80.0,
        # Aerial paths this near one of OSM's are OSM's.
        "aerial_beside_osm_meters": 6.0,
        # Dead ends shorter than this, short of a tee, green or the
        # clubhouse, are the grid's, not paths.
        "least_spur_meters": 12.0,
        # A stretch read from one source (OSM, the photos, made) shorter than
        # this is taken as its neighbours'.
        "least_source_run_meters": 20.0,
        "simplify_meters": 1.5,
        # Smoothed over this (a Gaussian's sigma), so corners are curves a
        # cart takes at full speed, but for a path doubling back sharper than
        # this, where a cart stops and turns.
        "smooth_meters": 8.0,
        "sharpest_turn_degrees": 150.0,
        # Turning more than this within smooth_meters either side of a point
        # is a hook tighter than smoothing makes drivable: the stretch is cut
        # there into two that meet.
        "hook_degrees": 120.0,
        # A loop shorter than this is two legs a cell apart, dropped.
        "least_loop_meters": 60.0,
        "aerial_surface": "gravel",
        "generated_surface": "gravel",
        "costs": {
            "osm_cartpath": 0.2,
            "osm_path": 0.3,
            "network": 0.35,
            "aerial": 0.5,
            "rough": 1.0,
            "fairway": 12.0,
            "near_fairway": 4.0,
            "outside_band": 0.5,
            "water": 40.0,
            # Off the mapped paths, where a course keeps only those.
            "gap": 20.0,
        },
        # A course has its own path network when its mapped paths alone join
        # this share of its greens to the next tee: coming within
        # mapped_end_reach_meters of each pin and tee, gaps in them no longer
        # than most_gap_meters.
        "own_network_share": 0.75,
        "mapped_end_reach_meters": 45.0,
        "most_gap_meters": 10.0,
    },
    # Where heights come from: the Danish lidar model where it covers the
    # course (osm_dhm.py), else the Terrarium tiles (osm_elevation.py). Each
    # sets the ground grid's cell to suit its detail.
    "elevation": {
        "enabled": True,
        # DHM squares are fetched at this many metres per pixel.
        "dhm": {"pixel_size": 1.0, "ground_cell_size": 2.0},
        # Terrarium tile zoom; 14 is ~5–8 m per pixel.
        "terrarium": {"zoom": 14, "ground_cell_size": 20.0},
    },
    # Green, bunker, water and fairway polygons as outlines (see osm_outline.py).
    "zones": {
        # Outline points closer than this to the line through their
        # neighbours are dropped.
        "simplify_meters": 0.5,
        # Smallest zone in square metres; a smaller one is grown to it, its shape kept.
        "min_area": {"green": 78.5, "bunker": 7.0, "water": 12.5},
        # The green made at the pin of a hole OSM maps without one.
        "missing_green_radius": 10.0,
        # A stream mapped as a line becomes a strip this wide either side of it,
        "stream_half_width": 2.5,
        # ... in pieces no longer than this along it.
        "stream_piece_length": 30.0,
        # Bunkers closer than this are one bunker (a mapping seam, not a
        # grass island), joined on a grid of this cell.
        "bunker_join_gap": 1.5,
        "bunker_join_cell": 0.25,
    },
    # The fairway made for a hole OSM maps without one, from real design
    # numbers (yards in the sources, metres here). It runs from the tee to
    # the pin, the tees sitting on it; where the course maps rough
    # (golf=rough) over it, that is rough and the fairway goes round it.
    "generated_fairway": {
        "sources": [
            "Brauer, 'Design Concepts: Debating fairway widths', Golf Course Industry: "
            "widths 25-65 yd, 40 yd standard (USGA Slope: a 20 handicap needs 40 yd, scratch 32 yd); "
            "narrowing from 200-300 yd off the tee; par 5 fairways usually narrower than par 4s",
        ],
        # 40 yd for a par 4; a par 5 narrower, 35 yd.
        "landing_width_meters": {"4": 36.6, "5": 32.0},
        # 200 yd out it narrows ...
        "narrow_from_meters": 182.9,
        # ... to 25 yd at the green, the narrowest of the range; a par 3 is
        # this wide all the way.
        "approach_width_meters": 22.9,
        # The grid mapped rough is cut out on, and the least piece left kept.
        "cell_meters": 1.0,
        "least_piece_square_meters": 100.0,
    },
    # The ground cover read from aerial data where an area's source covers
    # the course (osm_aerial.py; Denmark's is aerial_dk.py): fairways,
    # bunkers and ponds OSM does not map, and every tree. An area's own
    # numbers go under `sources.<name>`, over these.
    "aerial": {
        "enabled": True,
        # Read over the course world's box (osm_ground.world_box).
        "cell_meters": 1.0,
        # Signature values are averaged over this, past mowing stripes.
        "smooth_meters": 5.0,
        # Lower than this above the terrain is ground; trees stand higher.
        "ground_max_height_meters": 0.5,
        # The photos' edges are good to about this, through shadows and the
        # grass between fairway and rough.
        "simplify_meters": 1.5,
        "mown": {
            # How far from the hole's line its fairway can reach, and how
            # near the line a piece of it must come.
            "corridor_meters": 40.0,
            "line_reach_meters": 12.0,
            # The line's grass is read short of the tee and the green.
            "trim_tee_meters": 15.0,
            "trim_green_meters": 25.0,
            # The line's most alike share makes the signature; a cell within
            # this spread of it is that grass.
            "core_share": 0.75,
            "max_spread": 8.0,
            # Under this share of the line within reach of the grass, the
            # photo is no use there and the fairway is made from design numbers.
            "least_line_share": 0.5,
            "open_meters": 1.0,
            "close_meters": 3.0,
            "fill_square_meters": 400.0,
            "least_square_meters": 200.0,
        },
        "sand": {
            # Brighter than this percentile of the rough near the hole lines,
            # and less green than the grass by this much NDVI.
            "rough_percentile": 97.0,
            "less_green_by": 0.2,
            "least_square_meters": 6.0,
            "most_square_meters": 1500.0,
            # A path is long and thin: a bunker is at least this wide either
            # side of its middle, and no longer than this many circles that wide.
            "least_half_width_meters": 1.0,
            "most_elongation": 8.0,
            # A bunker is cut into the grass: within this of it.
            "grass_within_meters": 3.0,
        },
        # Paths: bare ground (less green than the grass by this NDVI) in
        # shapes no wider than this either side of their middle, this long
        # and this big, within reach of a hole line.
        "paths": {
            "less_green_by": 0.2,
            "most_half_width_meters": 2.5,
            "least_length_meters": 25.0,
            "least_square_meters": 40.0,
            "reach_meters": 80.0,
        },
        "water": {
            "beyond_corridor_meters": 30.0,
            # Darker in the infrared than this share of the grass's, and less
            # green than this NDVI (a shadow on grass is dark but green).
            "infrared_share": 0.25,
            "most_ndvi": -0.12,
            # Smaller dark patches are shadows of sheds and trees on paving.
            "least_square_meters": 200.0,
        },
        # Heavy rough: grass within `reach_meters` of a hole's line and
        # `clear_of_mown_meters` of its mown grass, green enough to be grass,
        # that stands this high off the terrain or is less green and
        # brighter than the course's rough by these; patches this big.
        "heavy_rough": {
            "reach_meters": 70.0,
            "clear_of_mown_meters": 4.0,
            "least_ndvi": 0.15,
            "least_height_meters": 0.25,
            "less_green_by": 0.08,
            "brighter_by": 0.03,
            "open_meters": 1.0,
            "close_meters": 2.0,
            "least_square_meters": 100.0,
        },
        # Bushes: green growth standing this high but short of a tree, this
        # far clear of the trees, in clumps this big; a clump wider than
        # the biggest bush is a thicket planted `spacing_meters` apart.
        "bushes": {
            "least_height_meters": 0.6,
            "clear_of_trees_meters": 2.0,
            "least_ndvi": 0.2,
            "least_square_meters": 2.0,
            "least_radius_meters": 0.6,
            "most_radius_meters": 3.0,
            "spacing_meters": 3.0,
        },
        "trees": {
            "least_height_meters": 2.5,
            # Smoother than this (the curvature of the surface, metres) is a roof.
            "roof_roughness_meters": 0.3,
            "least_roof_square_meters": 25.0,
            "top_smooth_meters": 1.5,
            "least_spacing_meters": 4.0,
            "least_crown_radius_meters": 1.0,
            "most_crown_radius_meters": 7.0,
            # A tree's trunk is this share of its height, and this thick
            # for each metre of its crown's radius. Its crown is as wide as
            # it is long, as an open-grown tree's is when grown (Hemery et
            # al., allometry of open-grown ash and sycamore), so its width
            # follows its height; the aerial outline only finds the tree.
            "trunk_share": 0.45,
            "trunk_radius_per_crown": 0.14,
            # A crown this green in the spring infrared is an evergreen (the
            # broadleaves are bare when the photo is flown; their crowns read
            # about 0, an evergreen's about 0.45); one this pointed (its top
            # over its crown, as a share of its height) is a spruce. A
            # broadleaf this close to a pond is a willow, one this small a
            # birch, and this share of the rest oak (else beech).
            "species": {
                "evergreen_ndvi": 0.3,
                "spruce_least_pointed": 0.4,
                "willow_water_meters": 12.0,
                "birch_most_radius_meters": 3.5,
                "birch_most_height_meters": 13.0,
                "oak_share": 0.4,
            },
        },
    },
    # The course world's ground grid (see osm_ground.py): its cell when it
    # is flat (no elevation; else the elevation source's), and how far past
    # the course map's view of the holes it reaches.
    "ground": {
        "flat_cell_size": 20.0,
        "margin": 150.0,
    },
    # The course file's sky (src/game/course_loader.cpp): the "MM-DD" day the
    # course is always played on and the clock it shows, Danish midsummer and
    # summer time by default, and optionally "clock_shift_hours", how far its
    # clock runs ahead of the shared one, and "lowest_sun_deg", how far its
    # sun may sink.
    "sky": {"date": "06-21", "utc_offset_hours": 2},
    # The course file's air (src/game/course_definition.h): DMI's 1991-2020
    # normals for Danish midsummer. Its elevation is the ground's height at
    # the course's origin, from the elevation source (0 when there is none).
    "air": {"mean_temperature_c": 15.5, "daily_temperature_range_c": 8.5},
    # How fast its greens roll (stimpmeter feet): a Danish club's in season.
    "green_stimp_feet": 9.5,
    "courses": {},
}


def _deep_merge(base: dict, override: dict) -> dict:
    result = {key: _deep_merge(value, {}) if isinstance(value, dict) else value for key, value in base.items()}
    for key, value in override.items():
        if isinstance(value, dict) and isinstance(result.get(key), dict):
            result[key] = _deep_merge(result[key], value)
        elif isinstance(value, dict):
            result[key] = _deep_merge(value, {})
        else:
            result[key] = value
    return result


def load_generation_config(path: str | None, course_id: str | None = None) -> dict:
    config = _deep_merge({}, DEFAULT_CONFIG)
    if path:
        try:
            with open(path, "r", encoding="utf-8") as f:
                loaded = json.load(f)
            if isinstance(loaded, dict):
                config = _deep_merge(config, loaded)
        except FileNotFoundError:
            print(f"  [warn] config not found: {path}; using defaults", file=sys.stderr)
        except json.JSONDecodeError as e:
            print(f"  [warn] config parse failed: {path}: {e}; using defaults", file=sys.stderr)

    if course_id:
        course_overrides = config.get("courses", {}).get(course_id, {})
        if isinstance(course_overrides, dict):
            config = _deep_merge(config, course_overrides)
    return config

# ── Response cache ────────────────────────────────────────────────────────────

# Overpass is rate-limited and slow, and a single course import issues several
# large queries. Caching raw responses makes re-running the converter after a
# config tweak instant, and lets the verification harness replay a course
# offline. Set by main(); None disables caching.
_CACHE_DIR: Path | None = None
_CACHE_REFRESH = False


def set_cache(directory: str | Path | None, refresh: bool = False) -> None:
    global _CACHE_DIR, _CACHE_REFRESH
    _CACHE_DIR = Path(directory) if directory else None
    _CACHE_REFRESH = refresh
    if _CACHE_DIR:
        _CACHE_DIR.mkdir(parents=True, exist_ok=True)


def _cache_file(namespace: str, key: str) -> Path | None:
    if _CACHE_DIR is None:
        return None
    digest = hashlib.sha256(key.encode("utf-8")).hexdigest()[:24]
    return _CACHE_DIR / f"{namespace}_{digest}.json"


def _cache_read(namespace: str, key: str):
    path = _cache_file(namespace, key)
    if path is None or _CACHE_REFRESH or not path.exists():
        return None
    try:
        with open(path, "r", encoding="utf-8") as f:
            value = json.load(f)
    except (json.JSONDecodeError, OSError):
        return None
    osm_cache.touch(path)
    return value


def _cache_write(namespace: str, key: str, value) -> None:
    path = _cache_file(namespace, key)
    if path is None:
        return
    try:
        with open(path, "w", encoding="utf-8") as f:
            json.dump(value, f)
    except OSError as e:
        print(f"  [warn] could not write cache {path}: {e}", file=sys.stderr)


def _trim_cache() -> None:
    """Keeps the cache under the size limit in the default generator config."""
    limit = osm_cache.limit_bytes(Path(__file__).resolve().parent / "osm_golf_config.json")
    if _CACHE_DIR is not None and limit is not None:
        osm_cache.trim(_CACHE_DIR, limit)


# ── Overpass queries ──────────────────────────────────────────────────────────

class OverpassUnavailable(RuntimeError):
    """Every Overpass instance refused or failed to answer."""


def _throttle(bucket: str, min_interval: float) -> None:
    """
    Keep at least `min_interval` seconds between calls to a given service.

    Overpass and Nominatim are donated infrastructure running on a handful of
    machines. Their usage policies ask for a identifying User-Agent, roughly
    one request per second, and results cached rather than re-fetched. This
    plus the on-disk cache is what keeps a course import down to a handful of
    requests total.
    """
    now = time.monotonic()
    elapsed = now - _LAST_CALL.get(bucket, 0.0)
    if elapsed < min_interval:
        time.sleep(min_interval - elapsed)
    _LAST_CALL[bucket] = time.monotonic()


def _wait_for_overpass_slot(max_wait: float = 120.0) -> None:
    """
    Ask Overpass whether it has a free slot for us, and wait if it does not.

    This is the check the Overpass operators explicitly ask heavy clients to
    make. It costs one cheap request and means we queue politely instead of
    firing expensive queries at a server that is already saturated.
    """
    status_url = OVERPASS_INSTANCES[0].replace("/interpreter", "/status")
    deadline = time.monotonic() + max_wait
    while time.monotonic() < deadline:
        try:
            _throttle("overpass-status", 1.0)
            if requests is not None:
                text = requests.get(status_url, timeout=20, headers=_HEADERS).text
            else:
                req = urllib.request.Request(status_url, headers=_HEADERS, method="GET")
                with urllib.request.urlopen(req, timeout=20) as r:
                    text = r.read().decode("utf-8", "replace")
        except Exception:
            return  # Status unavailable is not a reason to refuse to work.

        match = re.search(r"(\d+)\s+slots available now", text)
        if match and int(match.group(1)) > 0:
            return
        if "slots available now" not in text:
            return

        wait_match = re.findall(r"Slot available after: .*?, in (\d+) seconds", text)
        wait = min(float(wait_match[0]), 30.0) + 1.0 if wait_match else 5.0
        print(f"  [info] waiting {wait:.0f}s for a free Overpass slot...", file=sys.stderr)
        time.sleep(wait)


OVERPASS_DISPATCHER_ERROR = re.compile(r"Dispatcher_Client|osm3s_osm_base|runtime error")
# A dispatcher error that only means the queue is full ("request_read_and_idx::
# timeout. The server is probably too busy"): overloaded, so back off and retry.
OVERPASS_BUSY_ERROR = re.compile(r"too busy|request_read_and_idx::timeout")


def _http_json(url: str, *, data: dict | None = None, timeout: int = 90) -> dict:
    """GET or POST (when `data` is given) and decode JSON, with or without requests."""
    if requests is not None:
        if data is None:
            r = requests.get(url, timeout=timeout, headers=_HEADERS)
        else:
            r = requests.post(url, data=data, timeout=timeout, headers=_HEADERS)
        r.raise_for_status()
        return r.json()

    if data is None:
        req = urllib.request.Request(url, headers=_HEADERS, method="GET")
    else:
        req = urllib.request.Request(
            url,
            data=urllib.parse.urlencode(data).encode("utf-8"),
            headers={**_HEADERS, "Content-Type": "application/x-www-form-urlencoded"},
            method="POST",
        )
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return json.loads(r.read().decode("utf-8"))


def _query(q: str) -> dict:
    """POST query to Overpass, trying fallback instances and backing off on 429."""
    cached = _cache_read("overpass", q)
    if cached is not None:
        return cached

    global _OVERPASS_REQUESTS

    last_err = None
    attempts = len(OVERPASS_INSTANCES) * 5
    for attempt in range(attempts):
        if _OVERPASS_REQUESTS >= MAX_OVERPASS_REQUESTS:
            raise RuntimeError(
                f"Stopping after {_OVERPASS_REQUESTS} Overpass requests. A single course "
                f"import should need well under {MAX_OVERPASS_REQUESTS}; something is "
                f"retrying in a loop. Re-run later rather than raising this limit.")

        index = attempt % len(OVERPASS_INSTANCES)
        url = OVERPASS_INSTANCES[index]
        if url in _DEAD_INSTANCES:
            continue
        timeout = OVERPASS_PRIMARY_TIMEOUT if index == 0 else OVERPASS_MIRROR_TIMEOUT
        if index == 0:
            _wait_for_overpass_slot()
        _throttle("overpass", OVERPASS_MIN_INTERVAL)
        try:
            _OVERPASS_REQUESTS += 1
            data = _http_json(url, data={"data": q}, timeout=timeout)
            _cache_write("overpass", q, data)
            return data
        except Exception as e:  # HTTP, transport and decode errors are all retryable
            last_err = e
            status = getattr(getattr(e, "response", None), "status_code", None) or getattr(e, "code", None)
            body = getattr(getattr(e, "response", None), "text", "") or ""
            busy = bool(OVERPASS_BUSY_ERROR.search(body))
            restarting = bool(OVERPASS_DISPATCHER_ERROR.search(body)) and not busy

            if busy:
                label = "is too busy"
            elif restarting:
                label = "is restarting its database backend"
            elif status:
                label = f"returned {status}"
            else:
                label = f"unreachable: {type(e).__name__}"

            # An instance whose database backend is mid-restart, or that we
            # cannot reach at all, will not recover inside one run. Write it
            # off now so the remaining attempts go somewhere that might answer,
            # instead of spending the retry budget on a machine that is down.
            if restarting or status is None:
                _DEAD_INSTANCES.add(url)
                print(f"  [warn] {url} {label}; skipping it for this run", file=sys.stderr)
                if all(u in _DEAD_INSTANCES for u in OVERPASS_INSTANCES):
                    break
                continue

            if attempt == attempts - 1:
                break
            # 429 and 504 are the server saying it is overloaded. Back off hard
            # and exponentially rather than treating it as a transient blip.
            round_number = attempt // len(OVERPASS_INSTANCES) + 1
            wait = 15.0 * (2 ** (round_number - 1)) if busy or status in (429, 504) else 3.0
            print(f"  [warn] {url} {label}; retrying in {wait:.0f}s...", file=sys.stderr)
            time.sleep(wait)
    tried = ", ".join(OVERPASS_INSTANCES)
    raise OverpassUnavailable(
        f"Every Overpass instance failed. Last error: {last_err}\n"
        f"Tried: {tried}\n"
        f"This usually means the servers are overloaded rather than anything being "
        f"wrong with the course or the query.\n"
        f"Check https://overpass-api.de/api/status and try again later, or pass "
        f"--overpass URL to use a different instance.\n"
        f"Whatever already downloaded is cached, so a re-run resumes from there.")


def _normalize_name(name: str) -> str:
    return re.sub(r"[^a-z0-9]+", " ", name.lower()).strip()


def _bounds_from_element(el: dict):
    b = el.get("bounds")
    if b:
        return b
    pts = _element_geom(el)
    if not pts:
        return None
    lats = [p[0] for p in pts]
    lons = [p[1] for p in pts]
    return {"minlat": min(lats), "minlon": min(lons),
            "maxlat": max(lats), "maxlon": max(lons)}


def _bounds_centroid(b: dict) -> tuple[float, float]:
    return ((b["minlat"] + b["maxlat"]) * 0.5,
            (b["minlon"] + b["maxlon"]) * 0.5)


def _latlon_distance_m(a_lat: float, a_lon: float, b_lat: float, b_lon: float) -> float:
    origin_lat = (a_lat + b_lat) * 0.5
    ax, az = _latlon_to_xz(a_lat, a_lon, origin_lat, a_lon)
    bx, bz = _latlon_to_xz(b_lat, b_lon, origin_lat, a_lon)
    return math.hypot(bx - ax, bz - az)


def _element_area_m2(el: dict) -> float:
    pts = _element_geom(el)
    if len(pts) < 3:
        b = _bounds_from_element(el)
        if not b:
            return 0.0
        lat, lon = _bounds_centroid(b)
        x1, z1 = _latlon_to_xz(b["minlat"], b["minlon"], lat, lon)
        x2, z2 = _latlon_to_xz(b["maxlat"], b["maxlon"], lat, lon)
        return abs((x2 - x1) * (z2 - z1))

    origin_lat, origin_lon = _centroid(pts)
    xz = [_latlon_to_xz(lat, lon, origin_lat, origin_lon) for lat, lon in pts]
    area = 0.0
    for a, b in zip(xz, xz[1:] + xz[:1]):
        area += a[0] * b[1] - b[0] * a[1]
    return abs(area) * 0.5


def _point_in_bounds(lat: float, lon: float, bounds: dict, pad_m: float = 0.0) -> bool:
    mid_lat = (bounds["minlat"] + bounds["maxlat"]) * 0.5
    lat_pad = pad_m / EARTH_METERS_PER_DEGREE_LAT
    cos_lat = max(0.01, abs(math.cos(math.radians(mid_lat))))
    lon_pad = pad_m / (EARTH_METERS_PER_DEGREE_LAT * cos_lat)
    return (bounds["minlat"] - lat_pad <= lat <= bounds["maxlat"] + lat_pad and
            bounds["minlon"] - lon_pad <= lon <= bounds["maxlon"] + lon_pad)


def _course_selection_score(el: dict, args) -> tuple:
    tags = el.get("tags", {})
    name = tags.get("name", "")
    b = _bounds_from_element(el)
    area = _element_area_m2(el)
    rel_rank = 0 if el.get("type") == "relation" else 1

    if args.lat is not None and args.lon is not None:
        inside = 0 if b and _point_in_bounds(args.lat, args.lon, b) else 1
        if b:
            c_lat, c_lon = _bounds_centroid(b)
        else:
            c_lat, c_lon = args.lat, args.lon
        return (inside, _latlon_distance_m(args.lat, args.lon, c_lat, c_lon), rel_rank, -area)

    wanted = _normalize_name(args.name or "")
    actual = _normalize_name(name)
    if wanted and actual == wanted:
        name_rank = 0
    elif wanted and (wanted in actual or actual in wanted):
        name_rank = 1
    else:
        name_rank = 2
    return (name_rank, rel_rank, -area, len(actual))


def _rank_course_candidates(elements: list[dict], args) -> list[dict]:
    return sorted(elements, key=lambda el: _course_selection_score(el, args))


def _format_osm_ref(el: dict) -> str:
    return f"{el.get('type', '?')}/{el.get('id', '?')}"


def _fetch_elements_by_ref(refs: list[tuple[str, int]]) -> list[dict]:
    """Fetch specific OSM elements with full geometry and bounding boxes."""
    if not refs:
        return []
    body = "\n".join(f"  {kind}({oid});" for kind, oid in refs)
    return _query(f"[out:json][timeout:60];\n(\n{body}\n);\nout geom;").get("elements", [])


def _nominatim_search(name: str, limit: int = 20) -> list[tuple[str, int]]:
    """
    Geocode a course name to OSM refs.

    Overpass has no name index, so `way["name"~"..."]` is a planet-wide scan:
    it takes minutes when it does not simply time out or get rate-limited.
    Nominatim *is* a name index, answers in well under a second, and hands back the very
    OSM ids Overpass wants.
    """
    key = f"{name}|{limit}"
    cached = _cache_read("nominatim", key)
    if cached is None:
        url = NOMINATIM_URL + "?" + urllib.parse.urlencode({
            "q": name,
            "format": "jsonv2",
            "limit": limit,
            "extratags": 1,
        })
        try:
            _throttle("nominatim", NOMINATIM_MIN_INTERVAL)
            cached = _http_json(url, timeout=45)
        except Exception as e:
            print(f"  [warn] name lookup unavailable ({type(e).__name__}); "
                  f"falling back to Overpass search", file=sys.stderr)
            return []
        _cache_write("nominatim", key, cached)

    refs = []
    for entry in cached:
        kind = entry.get("osm_type")
        oid = entry.get("osm_id")
        if kind not in ("way", "relation") or oid is None:
            continue
        # Nominatim returns the clubhouse node, the restaurant, the car park…
        # Keep only things that could be the course polygon itself.
        category, feature = entry.get("category"), entry.get("type")
        if (category, feature) not in (("leisure", "golf_course"), ("landuse", "recreation_ground")):
            extra = entry.get("extratags") or {}
            if extra.get("leisure") != "golf_course" and extra.get("golf") != "course":
                continue
        refs.append((kind, int(oid)))
    return refs


def _find_course(args) -> tuple[dict, str]:
    """Returns (course_element, course_name). Exits on failure."""
    els: list[dict] = []

    if args.id:
        num = args.id.lstrip("RrWw")
        kind = "way" if args.id.upper().startswith("W") else "relation"
        els = _fetch_elements_by_ref([(kind, int(num))])
    elif args.lat is not None and args.lon is not None:
        els = _query(f"""[out:json][timeout:60];
(
  relation["leisure"="golf_course"](around:8000,{args.lat},{args.lon});
  way["leisure"="golf_course"](around:8000,{args.lat},{args.lon});
);
out geom;""").get("elements", [])
    else:
        print("  Resolving name via Nominatim...", file=sys.stderr)
        els = _fetch_elements_by_ref(_nominatim_search(args.name))
        if not els:
            # Last resort: a bounded Overpass regex. Slow, but better than
            # telling the user the course does not exist.
            print("  Nominatim found nothing; trying a direct Overpass name search "
                  "(this can take a minute)...", file=sys.stderr)
            escaped = args.name.replace('"', '\\"')
            els = _query(f"""[out:json][timeout:180];
(
  relation["leisure"="golf_course"]["name"~"{escaped}",i];
  way["leisure"="golf_course"]["name"~"{escaped}",i];
);
out geom;""").get("elements", [])

    els = [el for el in els if el.get("type") in ("way", "relation")]
    if not els:
        print("No golf course found. Check spelling or try --lat/--lon.", file=sys.stderr)
        sys.exit(1)

    ranked = _rank_course_candidates(els, args)

    if getattr(args, "list_courses", False):
        print(f"\n{len(ranked)} candidate(s):", file=sys.stderr)
        for el in ranked:
            b = _bounds_from_element(el)
            centre = f"{_bounds_centroid(b)[0]:.5f},{_bounds_centroid(b)[1]:.5f}" if b else "?"
            print(f"  --id {'W' if el['type'] == 'way' else 'R'}{el['id']:<12} "
                  f"{el.get('tags', {}).get('name', 'Unknown'):<45} "
                  f"{_element_area_m2(el) / 10000.0:6.1f} ha  @ {centre}", file=sys.stderr)
        sys.exit(0)

    el = ranked[0]
    name = el.get("tags", {}).get("name", "Unknown Course")
    print(f"  Selected OSM {_format_osm_ref(el)}: {name}", file=sys.stderr)

    close = []
    best_score = _course_selection_score(el, args)
    for alt in ranked[1:4]:
        alt_score = _course_selection_score(alt, args)
        if args.lat is not None and args.lon is not None:
            if alt_score[0] == best_score[0] and alt_score[1] <= best_score[1] + 750.0:
                close.append(alt)
        elif alt_score[:2] == best_score[:2]:
            close.append(alt)
    if close:
        print("  [warn] close course alternatives were found:", file=sys.stderr)
        for alt in close:
            alt_name = alt.get("tags", {}).get("name", "Unknown Course")
            print(f"    {_format_osm_ref(alt)}: {alt_name}", file=sys.stderr)
    return el, name


def _bbox_string_for_course(course_el: dict, pad_m: float = 35.0) -> str:
    b = _bounds_from_element(course_el)
    if not b:
        print("Course has no geometry in OSM data.", file=sys.stderr)
        sys.exit(1)
    mid_lat = (b["minlat"] + b["maxlat"]) * 0.5
    lat_pad = pad_m / EARTH_METERS_PER_DEGREE_LAT
    cos_lat = max(0.01, abs(math.cos(math.radians(mid_lat))))
    lon_pad = pad_m / (EARTH_METERS_PER_DEGREE_LAT * cos_lat)
    return f"{b['minlat'] - lat_pad},{b['minlon'] - lon_pad},{b['maxlat'] + lat_pad},{b['maxlon'] + lon_pad}"


def _course_footprint_polygons(course_el: dict) -> list[list[tuple[float, float]]]:
    polygons = []
    geom = course_el.get("geometry", [])
    if len(geom) >= 3:
        polygons.append([(pt["lat"], pt["lon"]) for pt in geom])
    for member in course_el.get("members", []):
        geom = member.get("geometry", [])
        if len(geom) >= 3 and member.get("role", "outer") in ("", "outer", "outline", "perimeter"):
            polygons.append([(pt["lat"], pt["lon"]) for pt in geom])
    return polygons


def _point_in_polygon_xz(pt, poly) -> bool:
    x, z = pt
    inside = False
    j = len(poly) - 1
    for i in range(len(poly)):
        xi, zi = poly[i]
        xj, zj = poly[j]
        crosses = ((zi > z) != (zj > z)) and (x < (xj - xi) * (z - zi) / ((zj - zi) or 1e-9) + xi)
        if crosses:
            inside = not inside
        j = i
    return inside


def _point_to_polygon_distance_xz(pt, poly) -> float:
    if _point_in_polygon_xz(pt, poly):
        return 0.0
    return min(_point_segment_distance(pt, a, b) for a, b in zip(poly, poly[1:] + poly[:1]))


def _element_in_course_footprint(el: dict, course_el: dict, buffer_m: float = 45.0) -> bool:
    pts = _element_geom(el)
    if not pts:
        return False

    polygons = _course_footprint_polygons(course_el)
    b = _bounds_from_element(course_el)
    if not polygons:
        return bool(b and any(_point_in_bounds(lat, lon, b, buffer_m) for lat, lon in pts))

    origin_lat, origin_lon = _centroid([p for poly in polygons for p in poly])
    poly_xz = [[_latlon_to_xz(lat, lon, origin_lat, origin_lon) for lat, lon in poly] for poly in polygons]
    for lat, lon in pts:
        pt = _latlon_to_xz(lat, lon, origin_lat, origin_lon)
        if any(_point_to_polygon_distance_xz(pt, poly) <= buffer_m for poly in poly_xz):
            return True
    return False


def _other_courses(candidates: list[dict], course_el: dict) -> list[dict]:
    """The golf courses found around this one, but for itself and golf
    features also tagged leisure=golf_course (Ry's rough), which are not courses."""
    return [el for el in candidates
            if _element_key(el) != _element_key(course_el) and "golf" not in el.get("tags", {})]


def _drop_other_course_features(golf: list[dict], course_el: dict, other_courses: list[dict]) -> list[dict]:
    """
    Leave out the golf features of another course mapped next to or inside
    this one: those whose centre lies inside another leisure=golf_course
    polygon and not inside this course's own, or inside a course drawn within
    this one.

    Mollerup's "Pitch and Putt" is its own course drawn inside the main one;
    left in, its tees and greens attached to whichever main-course hole ended
    nearest. A feature where two boundaries merely overlap (the Old Course's
    edge with the New Course's) stays. Import the other course by its own --id.
    """
    others = [poly for course in other_courses for poly in _course_footprint_polygons(course)]
    own = _course_footprint_polygons(course_el)
    if not others:
        return golf
    origin_lat, origin_lon = _centroid([p for poly in others + own for p in poly])
    to_xz = lambda polys: [[_latlon_to_xz(lat, lon, origin_lat, origin_lon) for lat, lon in poly] for poly in polys]
    others_xz, own_xz = to_xz(others), to_xz(own)

    def inside_own(pt) -> bool:
        return any(_point_in_polygon_xz(pt, poly) for poly in own_xz)

    # A course drawn inside this one (Mollerup's Pitch and Putt inside Mollerup
    # Golf Club) owns everything within it; one that only overlaps an edge
    # does not.
    nested = [poly for poly in others_xz if sum(inside_own(p) for p in poly) >= 0.9 * len(poly)]

    def belongs_elsewhere(el: dict) -> bool:
        pts = _element_geom(el)
        if not pts:
            return False
        centre = _latlon_to_xz(*_centroid(pts), origin_lat, origin_lon)
        if any(_point_in_polygon_xz(centre, poly) for poly in nested):
            return True
        return (any(_point_in_polygon_xz(centre, poly) for poly in others_xz) and
                not inside_own(centre))

    kept = [el for el in golf if not belongs_elsewhere(el)]
    if len(kept) != len(golf):
        names = ", ".join(sorted({c.get("tags", {}).get("name", f"{c['type']}/{c['id']}") for c in other_courses}))
        print(f"  Left out {len(golf) - len(kept)} feature(s) of the neighbouring course(s): {names}",
              file=sys.stderr)
    return kept


def _is_golf_feature(el: dict) -> bool:
    tags = el.get("tags", {})
    return "golf" in tags or tags.get("natural") == "water"


def _as_water_hazard(el: dict) -> dict:
    """
    A pond on the course mapped only as natural=water (common: mappers draw
    the water, not its part in the game) plays as a water hazard.
    """
    tags = el.get("tags", {})
    if "golf" in tags or tags.get("natural") != "water":
        return el
    return {**el, "tags": {**tags, "golf": "water_hazard"}}


def _is_long_grass(el: dict) -> bool:
    """Grass left unmown: heath, grassland and meadow play as heavy rough."""
    tags = el.get("tags", {})
    return tags.get("natural") in ("heath", "grassland") or tags.get("landuse") == "meadow"


def _is_vegetation_feature(el: dict) -> bool:
    tags = el.get("tags", {})
    return (tags.get("natural") in ("tree", "tree_row", "wood", "scrub") or
            tags.get("landuse") == "forest" or _is_long_grass(el))


def _is_path_feature(el: dict) -> bool:
    tags = el.get("tags", {})
    highway = tags.get("highway")
    return tags.get("golf") == "cartpath" or highway in ("path", "service", "track", "footway", "pedestrian")


def _dedupe_elements(elements: list[dict]) -> list[dict]:
    out = []
    seen = set()
    for el in elements:
        key = _element_key(el)
        if key in seen:
            continue
        seen.add(key)
        out.append(el)
    return out


GOLF_SELECTORS = [
    'relation["golf"]',
    'way["golf"]',
    'node["golf"]',
    'way["natural"="water"]',
    'relation["natural"="water"]',
]
VEGETATION_SELECTORS = [
    'node["natural"="tree"]',
    'way["natural"="tree_row"]',
    'way["natural"="wood"]',
    'relation["natural"="wood"]',
    'way["landuse"="forest"]',
    'relation["landuse"="forest"]',
    'way["natural"="scrub"]',
    'relation["natural"="scrub"]',
    'way["natural"~"^(heath|grassland)$"]',
    'relation["natural"~"^(heath|grassland)$"]',
    'way["landuse"="meadow"]',
    'relation["landuse"="meadow"]',
]
COURSE_SELECTORS = [
    'way["leisure"="golf_course"]',
    'relation["leisure"="golf_course"]',
]
PATH_SELECTORS = [
    'way["highway"~"^(path|service|track|footway|pedestrian)$"]',
    'relation["highway"~"^(path|service|track|footway|pedestrian)$"]',
    'way["golf"="cartpath"]',
    'relation["golf"="cartpath"]',
]


def _course_area_prelude(course_el: dict) -> str | None:
    """
    An Overpass prelude that binds `.courseArea` to the course polygon.

    Scoping to the course *area* instead of its bounding box matters twice
    over. It is far cheaper for the server — a bbox around the Old Course also
    contains the town of St Andrews and six other courses — and it is more
    correct, because neighbouring courses never enter the result set in the
    first place.

    map_to_area works for a relation and for a closed way, which is how most
    single courses are mapped.
    """
    kind = course_el.get("type")
    if kind not in ("way", "relation"):
        return None
    return f"{kind}({course_el['id']})->.course;\n.course map_to_area->.courseArea;"


def _scoped_query(course_el: dict, selectors: list[str], timeout: int = 180) -> list[dict]:
    """
    Run one selector group against the course, area-scoped when possible.

    Each group is its own request so that a heavy one (paths through a town)
    cannot take the cheap ones down with it, and so a retry only repeats the
    part that failed.
    """
    prelude = _course_area_prelude(course_el)
    if prelude:
        body = "\n".join(f"  {sel}(area.courseArea);" for sel in selectors)
        query = f"[out:json][timeout:{timeout}];\n{prelude}\n(\n{body}\n);\nout geom;"
        try:
            # An empty result is an answer, not a failure: plenty of courses
            # genuinely have no scrub inside the boundary. Falling back to the
            # bbox here would pull in the surrounding town for nothing.
            return _query(query).get("elements", [])
        except OverpassUnavailable:
            raise
        except RuntimeError as e:
            print(f"  [warn] area-scoped query failed ({e}); falling back to the "
                  f"course bounding box", file=sys.stderr)

    bbox = _bbox_string_for_course(course_el)
    body = "\n".join(f"  {sel}({bbox});" for sel in selectors)
    return _query(f"[out:json][timeout:{timeout}];\n(\n{body}\n);\nout geom;").get("elements", [])


def _near_course_query(course_el: dict, selectors: list[str], reach_m: float, timeout: int = 180) -> list[dict]:
    """
    Elements inside the course and up to `reach_m` outside its boundary (the
    woods or fence lining a hole on the boundary are often just outside it).
    """
    prelude = _course_area_prelude(course_el)
    if not prelude:
        return _scoped_query(course_el, selectors)
    body = "\n".join(f"  {sel}(area.courseArea);\n  {sel}(around.course:{reach_m:.0f});"
                     for sel in selectors)
    query = f"[out:json][timeout:{timeout}];\n{prelude}\n(\n{body}\n);\nout geom;"
    return _query(query).get("elements", [])


def _fetch_elements(course_el: dict, tree_reach_m: float = DEFAULT_CONFIG["tree"]["outside_reach_m"]
                    ) -> tuple[list, list, list]:
    """
    Fetch golf, vegetation, and path/service elements scoped to the selected
    course; vegetation also `tree_reach_m` beyond its boundary.
    """
    relation_elements = []
    used_relation_scope = False
    if course_el.get("type") == "relation":
        rel_id = course_el["id"]
        data = _query(f"""[out:json][timeout:90];
relation({rel_id})->.course;
(
  .course;
  >;
);
out geom;""")
        relation_elements = data.get("elements", [])
        used_relation_scope = bool(relation_elements)

    fetched = list(relation_elements)
    fetched += _scoped_query(course_el, GOLF_SELECTORS)
    fetched += _scoped_query(course_el, PATH_SELECTORS)
    vegetation = _near_course_query(course_el, VEGETATION_SELECTORS, tree_reach_m)

    scoped = [el for el in _dedupe_elements(fetched)
              if _element_in_course_footprint(el, course_el)]
    other_courses = _other_courses(_scoped_query(course_el, COURSE_SELECTORS), course_el)
    golf = _drop_other_course_features([_as_water_hazard(el) for el in scoped if _is_golf_feature(el)],
                                       course_el, other_courses)
    trees = [el for el in _dedupe_elements(vegetation)
             if _is_vegetation_feature(el) and _element_in_course_footprint(el, course_el, tree_reach_m)]
    paths = [el for el in scoped if _is_path_feature(el)]

    if course_el.get("type") == "relation" and not used_relation_scope:
        print("  [warn] relation members were unavailable; relied on course-area query", file=sys.stderr)
    if not scoped and course_el.get("type") != "relation":
        print("  [warn] course has weak boundary data; bbox fallback may miss edge features", file=sys.stderr)
    return golf, trees, paths


FENCE_SELECTORS = [
    'way["barrier"="fence"]',
    'way["golf"="driving_range"]',
    'relation["golf"="driving_range"]',
]


def _fetch_fences(course_el: dict, fence_config: dict) -> tuple[list, list]:
    """(fences, driving ranges) in and around the course."""
    reach = float(fence_config["outside_reach_m"])
    found = [el for el in _dedupe_elements(_near_course_query(course_el, FENCE_SELECTORS, reach))
             if _element_in_course_footprint(el, course_el, reach)]
    fences = [el for el in found if el.get("tags", {}).get("barrier") == "fence" and len(_element_geom(el)) >= 2]
    ranges = [el for el in found if el.get("tags", {}).get("golf") == "driving_range"]
    return fences, ranges


STOP_SELECTORS = [
    'way["amenity"="parking"]',
    'relation["amenity"="parking"]',
    'way["highway"="service"]',
]


def _fetch_stop_places(course_el: dict, reach: float) -> list:
    """The car parks and service roads in the course or within `reach` of its
    boundary that the public may use: where the club's bus may park. Asked
    for by the boundary's box, not `around` it: Overpass finds nothing around
    some boundaries (Jelling's and Mollerup's par 3s) that a box finds."""
    bbox = _bbox_string_for_course(course_el, reach)
    body = "\n".join(f"  {sel}({bbox});" for sel in STOP_SELECTORS)
    elements = _query(f"[out:json][timeout:180];\n(\n{body}\n);\nout geom;").get("elements", [])
    found = [el for el in _dedupe_elements(elements) if _element_in_course_footprint(el, course_el, reach)]
    return [el for el in found if el.get("tags", {}).get("access") not in ("private", "no")]


def _bus_stop(cart_holes: list[dict], hole_jsons: dict, path_elements: list, places: list, fences: list,
              land_trees: list, origin_lat: float, origin_lon: float, config: dict) -> dict | None:
    """osm_bus_stop.choose over `places` (_fetch_stop_places) and the course's own service roads,
    kept clear of every hole's zones, mapped tees and game tee box, its trees
    and the land's (`land_trees`, course world trees), fences and mapped cart paths."""
    rules = config["bus_stop"]
    bus = osm_bus_stop.load_bus()
    pad = float(config["cart_paths"]["tee_pad_radius_meters"])
    rings = [ring for h in cart_holes for key in ("greens", "bunkers", "waters", "fairways", "tees") for ring in h[key]]
    rings += [osm_outline.circle(h["tee"], pad) for h in cart_holes]
    halves = [max(float(hole_jsons[num]["spline"]["width"]), float(hole_jsons[num]["spline"]["rough_width"])) * 0.5
              for num in sorted(hole_jsons)]
    rings += osm_bus_stop.play_corridors([h["line"] for h in cart_holes], halves)
    trees = []
    leaf = float(config["tree"]["leaf_radius"])
    for h, num in zip(cart_holes, sorted(hole_jsons)):
        trees += [(t["position"][0] + h["tee"][0], t["position"][2] + h["tee"][1], float(t.get("leaf_radius", leaf)))
                  for t in hole_jsons[num].get("trees", [])]
    trees += [(t["position"][0], t["position"][2], float(t.get("leaf_radius", leaf))) for t in land_trees]
    cart = [_path_polyline(el, origin_lat, origin_lon) for el in path_elements if el.get("tags", {}).get("golf") == "cartpath"]
    lines = [line for line in cart if line] + [[(p[0], p[2]) for p in fence["poles"]] for fence in fences]
    service = _dedupe_elements(path_elements + places)
    roads = [line for line in (_path_polyline(el, origin_lat, origin_lon) for el in service
                               if el.get("tags", {}).get("highway") == "service" and el.get("tags", {}).get("golf") != "cartpath")
             if line]
    parks = [pts for el in places if el.get("tags", {}).get("amenity") == "parking"
             for pts, closed in _element_shapes_xz(el, origin_lat, origin_lon) if closed and len(pts) >= 3]
    clearance = float(rules["clearance_bus_lengths"]) * 2.0 * bus["half_length"]
    line = cart_holes[0]["line"]
    way = (line[1][0] - line[0][0], line[1][1] - line[0][1])
    length = math.hypot(*way) or 1.0
    return osm_bus_stop.choose(parks, roads, cart_holes[0]["tee"], osm_bus_stop.Obstacles(rings, lines, trees),
                               {**rules, "clearance_meters": clearance}, bus, (way[0] / length, way[1] / length))


def _height_tag(value) -> float | None:
    """Metres from an OSM height tag ("12", "12 m", "1.8"); None if absent or not a length."""
    m = re.fullmatch(r"\s*(\d+(?:\.\d+)?)\s*(m)?\s*", str(value)) if value is not None else None
    return float(m.group(1)) if m and float(m.group(1)) > 0.0 else None


def fence_height(el: dict, ranges: list, origin_lat: float, origin_lon: float, fence_config: dict) -> tuple[float, str]:
    """A fence's height, and where it came from: "tag", "driving_range" or "default"."""
    tagged = _height_tag(el.get("tags", {}).get("height"))
    if tagged is not None:
        return tagged, "tag"
    reach = float(fence_config["driving_range_reach_m"])
    for pt in _to_xz_list([el], origin_lat, origin_lon):
        for course_range in ranges:
            if _point_in_element_xz(pt, course_range, origin_lat, origin_lon, pad_m=reach):
                return float(fence_config["driving_range_height_m"]), "driving_range"
    return float(fence_config["default_height_m"]), "default"


def fences_to_json(fences: list, ranges: list, origin_lat: float, origin_lon: float, fence_config: dict) -> list[dict]:
    """
    The course world's fences: a pole at every node of each barrier=fence
    way, and evenly between two that are more than max_pole_spacing_m apart.
    Poles stand on the ground in the game, so their y is 0.
    """
    spacing = float(fence_config["max_pole_spacing_m"])
    out = []
    for el in fences:
        pts = _to_xz_list([el], origin_lat, origin_lon)
        poles = [pts[0]]
        for a, b in zip(pts, pts[1:]):
            gap = math.dist(a, b)
            if gap < 0.05:
                continue
            steps = max(1, math.ceil(gap / spacing)) if spacing > 0 else 1
            poles.extend((a[0] + (b[0] - a[0]) * k / steps, a[1] + (b[1] - a[1]) * k / steps)
                         for k in range(1, steps + 1))
        if len(poles) < 2:
            continue
        height, from_where = fence_height(el, ranges, origin_lat, origin_lon, fence_config)
        out.append({
            "poles": [_xyz_from_xz(p) for p in poles],
            "height": _r(height),
            "source": "osm",
            "osm_ref": _format_osm_ref(el),
            "height_from": from_where,
        })
    return out


# ── Geometry helpers ──────────────────────────────────────────────────────────

def _latlon_to_xz(lat, lon, origin_lat, origin_lon) -> tuple[float, float]:
    """
    Project WGS84 -> local metres: X = east, Z = south. The game's left is +X
    when facing +Z (see yaw_left in src/physics/vector_math.h), so with Z
    south, east is on the right when facing north, as on the real course; a
    Z-north frame mirrors every course. North is also up in the hole editor,
    which draws +Z downwards.
    """
    cos_lat = math.cos(math.radians(origin_lat))
    x = (lon - origin_lon) * cos_lat * EARTH_METERS_PER_DEGREE_LAT
    z = (origin_lat - lat) * EARTH_METERS_PER_DEGREE_LAT
    return x, z


def _xz_to_latlon(x, z, origin_lat, origin_lon) -> tuple[float, float]:
    """Inverse of _latlon_to_xz — needed to ask a DEM about a local point."""
    cos_lat = math.cos(math.radians(origin_lat)) or 1.0
    return (origin_lat - z / EARTH_METERS_PER_DEGREE_LAT,
            origin_lon + x / (cos_lat * EARTH_METERS_PER_DEGREE_LAT))


def _element_geom(el: dict) -> list[tuple[float, float]]:
    """Return list of (lat, lon) for any element type."""
    if el["type"] == "node":
        return [(el["lat"], el["lon"])]
    pts = [(pt["lat"], pt["lon"]) for pt in el.get("geometry", [])]
    if el["type"] == "relation":
        for member in el.get("members", []):
            pts.extend((pt["lat"], pt["lon"]) for pt in member.get("geometry", []))
    return pts


def _to_xz_list(elements, origin_lat, origin_lon) -> list[tuple[float, float]]:
    pts = []
    for el in elements:
        for lat, lon in _element_geom(el):
            pts.append(_latlon_to_xz(lat, lon, origin_lat, origin_lon))
    return pts


def _centroid(pts) -> tuple[float, float]:
    n = len(pts)
    return (sum(p[0] for p in pts) / n, sum(p[1] for p in pts) / n) if n else (0, 0)


def _aabb(pts) -> tuple:
    return (min(p[0] for p in pts), min(p[1] for p in pts),
            max(p[0] for p in pts), max(p[1] for p in pts))


def _fairway_centerline(poly_pts, tee, pin, n=5) -> list[tuple[float, float]]:
    """
    Slice the fairway polygon perpendicular to tee→pin at N positions,
    take the midpoint of each cross-section as a spline control point.
    Falls back to a straight line if polygon data is insufficient.
    """
    if len(poly_pts) < 3:
        return [tee] + [
            (tee[0] + (pin[0]-tee[0])*i/(n-1),
             tee[1] + (pin[1]-tee[1])*i/(n-1))
            for i in range(1, n)
        ]

    tx, tz = tee
    dx, dz = pin[0]-tx, pin[1]-tz
    length = math.hypot(dx, dz) or 1
    # Unit vector along hole (ua) and perpendicular (up)
    ua = (dx/length, dz/length)
    up = (-ua[1], ua[0])

    def proj_a(pt): return (pt[0]-tx)*ua[0] + (pt[1]-tz)*ua[1]
    def proj_p(pt): return (pt[0]-tx)*up[0] + (pt[1]-tz)*up[1]

    t_vals = [proj_a(p) for p in poly_pts]
    t_min, t_max = min(t_vals), max(t_vals)
    slice_w = (t_max - t_min) / n

    result = []
    for i in range(n):
        t_mid = t_min + slice_w * (i + 0.5)
        # Points in this slice
        sp = [proj_p(p) for p, tv in zip(poly_pts, t_vals)
              if abs(tv - t_mid) <= slice_w * 0.75]
        if len(sp) < 2:
            sp = [proj_p(p) for p in poly_pts]  # use all if slice is empty
        mid_p = (min(sp) + max(sp)) / 2
        wx = tx + t_mid*ua[0] + mid_p*up[0]
        wz = tz + t_mid*ua[1] + mid_p*up[1]
        result.append((wx, wz))
    return result


def _control_point_count(length_m: float) -> int:
    """
    How many spline control points a hole of this length deserves.

    Five was fixed regardless of length, which under-described a 550 m par 5
    and over-described a 150 m par 3. Roughly one point per 45 m keeps a
    dogleg's shape without chasing OSM vertex noise.
    """
    return max(4, min(14, int(round(length_m / 45.0)) + 3))


def _snap_endpoints(line, tee, pin, snap_radius: float = 55.0):
    """
    Force a centreline to start at the tee and end at the pin.

    An OSM golf=hole way is drawn from somewhere on the teeing ground to
    somewhere on the green, which is close to but not exactly the tee marker
    and pin we position the hole with. Left alone, the spline starts a few
    metres off the tee, which shows up in-game as the ball spawning beside the
    fairway ribbon rather than on it.
    """
    out = list(line)
    if not out:
        return [tee, pin]

    if math.hypot(out[0][0] - tee[0], out[0][1] - tee[1]) <= snap_radius:
        out[0] = tee
    else:
        out.insert(0, tee)

    if math.hypot(out[-1][0] - pin[0], out[-1][1] - pin[1]) <= snap_radius:
        out[-1] = pin
    else:
        out.append(pin)
    return out


def _line_spans_hole(line, tee, pin) -> bool:
    """
    Is this OSM way plausibly the centreline of *this* hole?

    Guards against a hole way that was mis-tagged, only partially drawn, or
    grouped onto the wrong hole. A real centreline runs from near the tee to
    near the green and is not wildly longer than the straight distance.
    """
    if len(line) < 2:
        return False
    direct = math.hypot(pin[0] - tee[0], pin[1] - tee[1])
    if direct < 1.0:
        return False

    length = _polyline_length(line)
    if not (direct * 0.85 <= length <= direct * 2.0):
        return False

    # Endpoints must actually reach the tee and the green.
    reach = max(45.0, direct * 0.2)
    return (math.hypot(line[0][0] - tee[0], line[0][1] - tee[1]) <= reach and
            math.hypot(line[-1][0] - pin[0], line[-1][1] - pin[1]) <= reach)


def _hole_centerline(h: dict, line_pts, fw_pts, tee_xz, pin_xz,
                     hole_config: dict) -> tuple[list, float, float, str]:
    """
    Build the spline control points for one hole.

    Source priority:
      1. The OSM `golf=hole` way. This is the surveyed line of play, which is
         what a scorecard measures and what a dogleg actually follows.
      2. The fairway polygon's centreline, when no hole way exists.
      3. A straight tee→pin line.

    Width always comes from the fairway polygon when there is one, regardless
    of which source shaped the centreline.
    """
    direct = math.hypot(pin_xz[0] - tee_xz[0], pin_xz[1] - tee_xz[1])

    fallback_width = float(hole_config.get("fallback_width", 20.0))
    max_width = float(hole_config.get("max_width", 70.0))

    width = fallback_width
    if len(fw_pts) >= 4:
        measured = _fairway_width(fw_pts, tee_xz, pin_xz)
        # Links courses share one huge fairway polygon between two holes, and
        # measuring across it yields a 250 m "fairway". Anything wider than a
        # real fairway means the polygon is not this hole's alone.
        width = measured if 8.0 <= measured <= max_width else fallback_width
    rough_width = round(width * float(hole_config.get("rough_width_multiplier", 1.55)), 1)

    # A fairway polygon is only trustworthy for shape if it is also a plausible
    # width. Links courses share one polygon between two holes, and its
    # "centre" then runs down the gap between them.
    fairway_usable = len(fw_pts) >= 4 and width != fallback_width

    if _line_spans_hole(line_pts, tee_xz, pin_xz):
        if len(line_pts) <= 2 and fairway_usable:
            # The hole way is a bare tee→green segment: correct length, no
            # shape. The fairway polygon knows where the hole actually bends,
            # so take its centreline and pin it to the hole way's endpoints.
            ctrl = _snap_endpoints(
                _fairway_centerline(fw_pts, tee_xz, pin_xz, n=_control_point_count(direct)),
                tee_xz, pin_xz, snap_radius=1e9)
            # Only if it produces a believable dogleg. A short par 3 has no
            # bend to find, and slicing its surrounding fairway invents one —
            # it added 33 m to Augusta's 12th, which is a straight 142 m shot.
            if _polyline_length(ctrl) <= max(direct * 1.15, direct + 15.0):
                return ctrl, width, rough_width, "fairway_shape"
        snapped = _snap_endpoints(line_pts, tee_xz, pin_xz)
        n = _control_point_count(_polyline_length(snapped))
        return _resample_polyline(snapped, n), width, rough_width, "hole_way"

    if len(fw_pts) >= 4:
        n = _control_point_count(direct)
        ctrl = _fairway_centerline(fw_pts, tee_xz, pin_xz, n=n)
        return _snap_endpoints(ctrl, tee_xz, pin_xz, snap_radius=1e9), width, rough_width, "fairway"

    if len(line_pts) >= 2:
        # A hole way that failed the span check is still better than nothing;
        # snapping its ends keeps the tee and pin authoritative.
        snapped = _snap_endpoints(line_pts, tee_xz, pin_xz)
        n = _control_point_count(_polyline_length(snapped))
        return _resample_polyline(snapped, n), width, rough_width, "hole_way_partial"

    n = _control_point_count(direct)
    straight = [(tee_xz[0] + (pin_xz[0] - tee_xz[0]) * i / (n - 1),
                 tee_xz[1] + (pin_xz[1] - tee_xz[1]) * i / (n - 1)) for i in range(n)]
    return straight, width, rough_width, "straight"


def _fairway_width(poly_pts, tee, pin) -> float:
    """Estimate average fairway width perpendicular to the tee→pin axis."""
    tx, tz = tee
    dx, dz = pin[0]-tx, pin[1]-tz
    length = math.hypot(dx, dz) or 1
    ua = (dx/length, dz/length)
    up = (-ua[1], ua[0])

    def proj_a(pt): return (pt[0]-tx)*ua[0] + (pt[1]-tz)*ua[1]
    def proj_p(pt): return (pt[0]-tx)*up[0] + (pt[1]-tz)*up[1]

    t_vals = [proj_a(p) for p in poly_pts]
    t_min, t_max = min(t_vals), max(t_vals)
    n = 6
    widths = []
    for i in range(n):
        t = t_min + (t_max-t_min)*(i+0.5)/n
        sw = (t_max-t_min)/n * 0.75
        perps = [proj_p(p) for p, tv in zip(poly_pts, t_vals) if abs(tv-t) <= sw]
        if len(perps) >= 2:
            widths.append(max(perps) - min(perps))
    return round(sum(widths)/len(widths), 1) if widths else 20.0


def _polyline_length(pts) -> float:
    return sum(math.hypot(b[0]-a[0], b[1]-a[1]) for a, b in zip(pts, pts[1:]))


def _resample_polyline(pts, n=5) -> list[tuple[float, float]]:
    """
    Return N evenly-spaced points along a line, ends included; one point is
    the line's middle. Duplicates if the line is degenerate.
    """
    if not pts or n < 1:
        return []
    if len(pts) == 1:
        return [pts[0]] * n

    total = _polyline_length(pts)
    if total <= 0.001:
        return [pts[0]] * n

    result = []
    targets = [total * i / (n - 1) for i in range(n)] if n > 1 else [total * 0.5]
    seg_start_dist = 0.0
    seg_index = 0

    for target in targets:
        while seg_index < len(pts) - 2:
            a = pts[seg_index]
            b = pts[seg_index + 1]
            seg_len = math.hypot(b[0]-a[0], b[1]-a[1])
            if seg_start_dist + seg_len >= target:
                break
            seg_start_dist += seg_len
            seg_index += 1

        a = pts[seg_index]
        b = pts[seg_index + 1]
        seg_len = math.hypot(b[0]-a[0], b[1]-a[1])
        t = 0.0 if seg_len <= 0.001 else (target - seg_start_dist) / seg_len
        result.append((a[0] + (b[0]-a[0])*t, a[1] + (b[1]-a[1])*t))

    return result


def _point_segment_distance(pt, a, b) -> float:
    ax, az = a
    bx, bz = b
    px, pz = pt
    dx, dz = bx - ax, bz - az
    denom = dx*dx + dz*dz
    if denom <= 0.001:
        return math.hypot(px-ax, pz-az)
    t = max(0.0, min(1.0, ((px-ax)*dx + (pz-az)*dz) / denom))
    cx, cz = ax + dx*t, az + dz*t
    return math.hypot(px-cx, pz-cz)


def _point_polyline_distance(pt, line_pts) -> float:
    if not line_pts:
        return float("inf")
    if len(line_pts) == 1:
        return math.hypot(pt[0]-line_pts[0][0], pt[1]-line_pts[0][1])
    return min(_point_segment_distance(pt, a, b) for a, b in zip(line_pts, line_pts[1:]))


# ── Hole grouping ─────────────────────────────────────────────────────────────

def _empty_hole() -> dict:
    return {"lines": [], "tees": [], "pins": [], "fairways": [], "greens": [],
            "bunkers": [], "waters": [], "trees_abs": [], "bushes_abs": [], "long_grass": [], "tags": {}}


def _classify_into(el: dict, h: dict):
    tag = el.get("tags", {}).get("golf", "")
    h["tags"].update(el.get("tags", {}))
    if tag == "hole":                                   h["lines"].append(el)
    elif tag == "tee":                                  h["tees"].append(el)
    elif tag in ("pin", "flagstick"):                   h["pins"].append(el)
    elif tag == "fairway":                              h["fairways"].append(el)
    elif tag == "green":                                h["greens"].append(el)
    elif tag in ("bunker", "sand"):                     h["bunkers"].append(el)
    elif tag in ("water_hazard", "lateral_water_hazard", "water"): h["waters"].append(el)


def _element_key(el: dict) -> tuple[str, int]:
    return (el["type"], el["id"])


PRACTICE_PATTERN = re.compile(r"practice|putting|chipping|driving|range|øve", re.IGNORECASE)


def _parse_hole_numbers(tags: dict) -> list[int]:
    """
    Every hole number an element belongs to.

    Usually one, but links courses share a green or a fairway between two
    holes and label it "3/15" or "2;16". Returning a list lets a shared green
    be attached to both holes instead of whichever one happened to win a
    nearest-neighbour test — which is why half the Old Course used to import
    with no putting surface at all.

    `name` is consulted as well as `ref`/`hole` because shared features are
    commonly labelled that way, but only when the name is purely numeric, so a
    bunker called "Hell Bunker" is never mistaken for a hole number.
    """
    numbers: list[int] = []
    for key in ("ref", "hole", "name"):
        raw = tags.get(key)
        if raw is None:
            continue
        text = str(raw).strip()
        if key == "name" and PRACTICE_PATTERN.search(text):
            return []
        parts = re.split(r"[\s/;,&+-]+", text)
        parsed = []
        for part in parts:
            part = part.lstrip("#").strip()  # "#17" is a label, not a name
            if not part:
                continue
            m = re.fullmatch(r"\d{1,2}", part) or re.fullmatch(
                r"(?:hole|hul)\s*(\d{1,2})", part, re.IGNORECASE)
            if not m:
                parsed = []
                break
            num = int(m.group(1) if m.lastindex else m.group())
            if not 1 <= num <= 36:
                parsed = []
                break
            parsed.append(num)
        for num in parsed:
            if num not in numbers:
                numbers.append(num)
        if numbers:
            break
    return numbers


def _parse_hole_num(tags: dict):
    numbers = _parse_hole_numbers(tags)
    return numbers[0] if numbers else None


def _looks_like_course_hole_line(el: dict) -> bool:
    return el.get("tags", {}).get("golf") == "hole" and len(_element_geom(el)) >= 2


def _hole_line_xz(h: dict, origin_lat: float, origin_lon: float) -> list[tuple[float, float]]:
    lines = []
    for line in h["lines"]:
        pts = _to_xz_list([line], origin_lat, origin_lon)
        if len(pts) >= 2:
            lines.append(pts)
    if not lines:
        return []
    return max(lines, key=_polyline_length)


def _put_own_green_first(h: dict, origin_lat: float, origin_lon: float) -> None:
    """
    The hole's own green and pin first among its greens and pins: those
    nearest an end of its line. Orientation and the pin read the first of
    each, and a hole can pick up a second, such as another layout's green
    and pin beside its tee (Horsens' par 3 green 47 m from the big course's
    1st tee).
    """
    line = _hole_line_xz(h, origin_lat, origin_lon)
    if not line:
        return

    def distance_to_line_end(el: dict) -> float:
        pts = _to_xz_list([el], origin_lat, origin_lon)
        if not pts:
            return float("inf")
        if len(pts) < 3:
            return min(math.hypot(end[0] - pts[0][0], end[1] - pts[0][1]) for end in (line[0], line[-1]))
        return min(_point_to_polygon_distance_xz(end, pts) for end in (line[0], line[-1]))

    h["greens"].sort(key=distance_to_line_end)
    h["pins"].sort(key=distance_to_line_end)


def _hole_anchor_xz(h: dict, origin_lat: float, origin_lon: float) -> tuple[float, float]:
    line = _hole_line_xz(h, origin_lat, origin_lon)
    if line:
        return _centroid(line)
    pts = _to_xz_list(h["tees"] + h["pins"] + h["greens"] + h["fairways"], origin_lat, origin_lon)
    return _centroid(pts) if pts else (0.0, 0.0)


def _oriented_hole_line_xz(h: dict, origin_lat: float, origin_lon: float) -> list[tuple[float, float]]:
    """
    Return the hole's centreline running tee end → green end.

    Orientation is decided by the green, not the tees. A hole has exactly one
    green but often three or four tee boxes strung out over 400 m, and one of
    those may be the next hole's tee that landed here during spatial grouping.
    Averaging them put the "tee" in the middle of the hole and flipped the line
    at random; the green is unambiguous.
    """
    line = _hole_line_xz(h, origin_lat, origin_lon)
    if len(line) < 2:
        return line

    target = None
    pin_pts = _to_xz_list(h["pins"][:1], origin_lat, origin_lon)
    if pin_pts:
        target = _centroid(pin_pts)
    elif h["greens"]:
        green_pts = _to_xz_list(h["greens"][:1], origin_lat, origin_lon)
        if green_pts:
            target = _centroid(green_pts)

    if target is not None:
        start_d = math.hypot(target[0]-line[0][0], target[1]-line[0][1])
        end_d = math.hypot(target[0]-line[-1][0], target[1]-line[-1][1])
        # The end nearest the green must be last.
        return list(reversed(line)) if start_d < end_d else line

    # No green: fall back to the single tee nearest either end.
    tee_pts = _to_xz_list(h["tees"], origin_lat, origin_lon)
    if tee_pts:
        start_d = min(math.hypot(p[0]-line[0][0], p[1]-line[0][1]) for p in tee_pts)
        end_d = min(math.hypot(p[0]-line[-1][0], p[1]-line[-1][1]) for p in tee_pts)
        return list(reversed(line)) if end_d < start_d else line

    return line


def _select_tee_xz(h: dict, line, pin_xz, origin_lat: float, origin_lon: float):
    """
    Choose which of a hole's tee boxes the imported hole plays from.

    A well-mapped hole has one tee element per tee colour, and spatial grouping
    can add a neighbouring hole's tee on top of that. Taking the first one in
    the list gave holes that started beside their own green.

    Among the tees that actually sit at the start of this hole, the back tee is
    chosen — the one furthest from the pin. That is the tee a published
    scorecard measures from, so it is the one that makes the imported hole play
    its real length.
    """
    candidates = []
    for el in h["tees"]:
        pts = _to_xz_list([el], origin_lat, origin_lon)
        if pts:
            candidates.append(_centroid(pts))
    if not candidates:
        return None

    if not (line and len(line) >= 2):
        if pin_xz is not None and len(candidates) > 1:
            return max(candidates, key=lambda c: math.hypot(c[0]-pin_xz[0], c[1]-pin_xz[1]))
        return candidates[0]

    start = line[0]
    # A tee nearer the line's green end than its start is another hole's (the
    # next tee beside Ry's 18th green); with none left the line's start is the tee.
    end = line[-1]
    candidates = [c for c in candidates
                  if math.hypot(c[0]-start[0], c[1]-start[1]) < math.hypot(c[0]-end[0], c[1]-end[1])]
    if not candidates:
        return None
    distances = [math.hypot(c[0]-start[0], c[1]-start[1]) for c in candidates]
    nearest = min(distances)
    # Everything within 60 m of the line start is a tee box for this hole;
    # anything further away belongs to a different hole.
    near_start = [c for c, d in zip(candidates, distances) if d <= nearest + 60.0]
    if len(near_start) == 1 or pin_xz is None:
        return near_start[0]

    # Among this hole's tee boxes, pick the one that makes the hole play the
    # length the surveyed centreline says it is. Simply taking the tee furthest
    # from the pin reaches past the back tee onto a neighbouring hole's, which
    # stretched Augusta's 15th by 60 m. Off the line's start counts too: two
    # tees as far from the pin can sit 60 m apart (Holluf Park's 7th).
    target = _polyline_length(line)
    return min(near_start,
               key=lambda c: math.hypot(math.hypot(c[0]-pin_xz[0], c[1]-pin_xz[1]) - target,
                                        math.hypot(c[0]-start[0], c[1]-start[1])))


def _assign_to_existing_holes(unassigned: list, holes: dict, origin_lat: float, origin_lon: float):
    hole_shapes = {}
    for num, h in holes.items():
        line = _oriented_hole_line_xz(h, origin_lat, origin_lon)
        anchor = _hole_anchor_xz(h, origin_lat, origin_lon)
        hole_shapes[num] = (line, anchor)

    for el in unassigned:
        tag = el.get("tags", {}).get("golf", "")
        if tag == "hole":
            continue
        pts = _to_xz_list([el], origin_lat, origin_lon)
        if not pts:
            continue
        pt = _centroid(pts)

        distances = {}
        for num, (line, anchor) in hole_shapes.items():
            if line and tag in ("tee", "green", "pin", "flagstick"):
                # Tees and greens belong at an *end* of a hole, not alongside it.
                d = min(math.hypot(pt[0]-line[0][0], pt[1]-line[0][1]),
                        math.hypot(pt[0]-line[-1][0], pt[1]-line[-1][1]))
            elif line:
                d = _point_polyline_distance(pt, line)
            else:
                d = math.hypot(pt[0]-anchor[0], pt[1]-anchor[1])
            distances[num] = d

        if not distances:
            continue
        best_num = min(distances, key=distances.get)
        best_d = distances[best_num]

        threshold = {
            "tee": 90.0,
            "green": 120.0,
            "pin": 120.0,
            "flagstick": 120.0,
            "fairway": 140.0,
            "bunker": 160.0,
            "sand": 160.0,
            "water_hazard": 180.0,
            "lateral_water_hazard": 180.0,
            "water": 180.0,
        }.get(tag, 0.0)

        if best_num is None or best_d > threshold:
            continue

        _classify_into(el, holes[best_num])

        # A shared green sits at the end of two holes at once. When a second
        # hole also finishes right on it, give it that green too — otherwise
        # one of the pair imports with nothing to putt on. The radius is tight
        # on purpose: a merely *nearby* green belongs to its own hole, and
        # attaching it here would stack two greens on one pin.
        if tag == "green" and len(pts) >= 3:
            # Whether two holes really share a green is answered by the green
            # itself, not by a distance threshold: both holes must finish *on
            # the polygon*. A links double green is big enough for that; on a
            # compact par-3 course the next green is 25 m away and no hole but
            # its own ends on it. Comparing against centroids instead handed
            # half of Marienlyst's holes a second green.
            for num, (line, _anchor) in hole_shapes.items():
                if num == best_num or not line:
                    continue
                if _point_to_polygon_distance_xz(line[-1], pts) <= 12.0:
                    _classify_into(el, holes[num])


def _element_length_m(el: dict) -> float:
    pts = _element_geom(el)
    return sum(_latlon_distance_m(a[0], a[1], b[0], b[1]) for a, b in zip(pts, pts[1:]))


def _resolve_duplicate_hole_lines(elements: list) -> list:
    """
    Drop hole centrelines belonging to a second course inside the same boundary.

    A single `leisure=golf_course` polygon often covers more than one course —
    Augusta National's contains the Par 3 Course, so refs 1–9 appear twice.
    Left alone, the two sets merge: a 410 m par 4 and a 125 m par 3 become one
    hole, and the par tag of whichever won is applied to it.

    Holes whose ref appears only once are treated as the real course, and each
    contested ref is resolved to the candidate that sits nearest to them and
    is closest to their typical length. Both signals are needed: proximity
    alone can be fooled where the two courses interleave, and length alone
    would pick wrong on a course with a genuinely short hole.
    """
    lines = [el for el in elements if el.get("tags", {}).get("golf") == "hole"]
    by_ref: dict[int, list] = {}
    for el in lines:
        num = _parse_hole_num(el.get("tags", {}))
        if num is not None:
            by_ref.setdefault(num, []).append(el)

    # Lines for one hole from different tee sets (Kalø's 5th and 7th: one line
    # from the white tee, one from the yellow) end on the same green. They are
    # one hole, not two courses: keep the back tee's, the longest.
    tee_variants = set()
    for ref, els in by_ref.items():
        if len(els) < 2:
            continue
        longest = max(els, key=_element_length_m)
        ends = _element_geom(longest)
        for el in els:
            if el is longest:
                continue
            pts = _element_geom(el)
            if min(_latlon_distance_m(*a, *b) for a in (pts[0], pts[-1]) for b in (ends[0], ends[-1])) <= 25.0:
                tee_variants.add(_element_key(el))
        by_ref[ref] = [el for el in els if _element_key(el) not in tee_variants]
    if tee_variants:
        print(f"  Kept the back tee's line where {len(tee_variants)} hole(s) had one line per tee set",
              file=sys.stderr)
        elements = [el for el in elements if _element_key(el) not in tee_variants]

    contested = {ref: els for ref, els in by_ref.items() if len(els) > 1}
    if not contested:
        return elements

    def centroid_latlon(el):
        pts = _element_geom(el)
        return _centroid(pts) if pts else None


    anchors = [els[0] for ref, els in by_ref.items() if len(els) == 1]
    if not anchors:
        # Two complete courses share the boundary. Keep the longer one, which
        # is the championship course rather than an academy or par-3 layout.
        medians = {}
        for ref, els in by_ref.items():
            for i, el in enumerate(els):
                medians.setdefault(i, []).append(_element_length_m(el))
        best_index = max(medians, key=lambda i: sorted(medians[i])[len(medians[i]) // 2])
        anchors = [els[best_index] for els in by_ref.values() if len(els) > best_index]
        print("  [warn] two complete courses share this boundary; keeping the longer "
              "layout. Use --list and --id to import the other one.", file=sys.stderr)

    anchor_points = [p for p in (centroid_latlon(el) for el in anchors) if p]
    anchor_lengths = sorted(_element_length_m(el) for el in anchors)
    typical_length = anchor_lengths[len(anchor_lengths) // 2] if anchor_lengths else 300.0

    dropped = set()
    kept_lines: dict[int, list] = {}
    for ref, els in by_ref.items():
        if len(els) == 1:
            kept_lines[ref] = _element_geom(els[0])
            continue

        def score(el):
            point = centroid_latlon(el)
            if point is None or not anchor_points:
                return float("inf")
            nearest = min(_latlon_distance_m(point[0], point[1], a[0], a[1])
                          for a in anchor_points)
            length_penalty = abs(_element_length_m(el) - typical_length)
            return nearest + length_penalty

        keeper = min(els, key=score)
        kept_lines[ref] = _element_geom(keeper)
        for el in els:
            if _element_key(el) != _element_key(keeper):
                dropped.add(_element_key(el))

    # The other course duplicates more than its centrelines: its tees, pins,
    # greens and bunkers carry the same refs. Anything claiming a ref while
    # sitting far from that hole's kept centreline belongs to the layout we
    # just discarded.
    foreign = 0
    for el in elements:
        key = _element_key(el)
        if key in dropped or el.get("tags", {}).get("golf") == "hole":
            continue
        ref = _parse_hole_num(el.get("tags", {}))
        line = kept_lines.get(ref) if ref is not None else None
        if not line:
            continue
        point = centroid_latlon(el)
        if point is None:
            continue
        if min(_latlon_distance_m(point[0], point[1], a, b) for a, b in line) > 250.0:
            dropped.add(key)
            foreign += 1

    if dropped:
        print(f"  [warn] dropped {len(dropped) - foreign} hole centreline(s) and {foreign} "
              f"other feature(s) belonging to a second course inside this boundary",
              file=sys.stderr)
    return [el for el in elements if _element_key(el) not in dropped]


_PREFIXED_REF = re.compile(r"(\D*?)0*(\d{1,2})\s*")


def _ref_prefix_key(prefix: str) -> str:
    """A ref prefix by its letters alone: "PAYPLAY" for "Pay & Play - "."""
    return "".join(c for c in prefix if c.isalpha()).upper()


def _split_ref(tags: dict) -> tuple[str, int] | None:
    """("P", 3) for ref "P3", ("HOLLUFPARK", 12) for "Holluf Park 12", ("", 12)
    for "12"; None without a single-hole ref."""
    m = _PREFIXED_REF.fullmatch(str(tags.get("ref", "")))
    return (_ref_prefix_key(m.group(1)), int(m.group(2))) if m else None


def select_course_by_ref_prefix(elements: list, prefix: str, origin_lat: float, origin_lon: float) -> list:
    """
    Keep the course whose hole refs carry `prefix` ("" for plain numbers) when
    one boundary holds several courses told apart by ref, like Kalø's main
    course (1–18) and its par-3 course (P1–P9), or Odense's "Holluf Park 1"
    and "Pilebanen 1". Prefixes compare by their letters alone.

    Hole lines of the chosen course are renumbered to plain numbers and the
    other courses' lines are dropped. A feature with a ref follows its prefix;
    one without goes to whichever course has the nearest hole line, so neither
    course steals the other's greens and bunkers. With a single course in the
    boundary the elements come back unchanged.
    """
    prefix = _ref_prefix_key(prefix)
    lines = [el for el in elements if el.get("tags", {}).get("golf") == "hole" and _split_ref(el.get("tags", {}))]
    prefixes = {_split_ref(el["tags"])[0] for el in lines}
    if not prefixes and not prefix:
        # Nothing is numbered: grouping falls back to the hole lines and tees.
        return elements
    if prefix not in prefixes:
        found = ", ".join(repr(p) for p in sorted(prefixes)) or "none"
        raise ValueError(f"no holes with ref prefix {prefix!r} in this boundary (found: {found})")
    if prefixes == {prefix} and not prefix:
        return elements

    line_xz = [(_split_ref(el["tags"])[0] == prefix, _to_xz_list([el], origin_lat, origin_lon)) for el in lines]

    def nearest_line_is_ours(el) -> bool:
        pts = _to_xz_list([el], origin_lat, origin_lon)
        if not pts:
            return False
        point = _centroid(pts)
        ours = min((_point_polyline_distance(point, xz) for mine, xz in line_xz if mine and len(xz) > 1), default=math.inf)
        theirs = min((_point_polyline_distance(point, xz) for mine, xz in line_xz if not mine and len(xz) > 1), default=math.inf)
        return ours <= theirs

    selected = []
    foreign = 0
    for el in elements:
        tags = el.get("tags", {})
        ref = _split_ref(tags)
        if ref is not None:
            if ref[0] != prefix:
                foreign += tags.get("golf") != "hole"
                continue
            el = {**el, "tags": {**tags, "ref": str(ref[1])}}
        elif tags.get("golf") not in (None, "hole") and not nearest_line_is_ours(el):
            foreign += 1
            continue
        selected.append(el)
    kept = sum(1 for el in lines if _split_ref(el["tags"])[0] == prefix)
    print(f"  Course with ref prefix {prefix!r}: {kept} hole line(s); "
          f"dropped {len(lines) - kept} line(s) and {foreign} feature(s) of the other course(s)", file=sys.stderr)
    return selected


def _parse_osm_ref(text: str) -> tuple[str, int]:
    """("way", 123) for "W123", ("relation", 7) for "R7", ("node", 5) for "N5"."""
    kinds = {"W": "way", "R": "relation", "N": "node"}
    text = str(text).strip()
    if len(text) < 2 or text[0].upper() not in kinds or not text[1:].isdigit():
        raise ValueError(f"not an OSM id like W123: {text!r}")
    return kinds[text[0].upper()], int(text[1:])


def apply_hole_list(elements: list, specs: list) -> list:
    """
    Number a course's holes from the course's `holes` config, in play order.

    For courses whose OSM data carries no hole numbers. Each entry is either
    {"line": "W…"}, an unnumbered golf=hole way, or {"tee": "W…", "green": "W…"}
    for a hole mapped without one: the tee is a golf=tee element (its centre)
    or the hole's fairway (its point furthest from the green), and a straight
    hole line is made from there to the green's centre. "par" sets the par
    where OSM has none. Every hole line not in the list is dropped, so a
    practice hole or a second layout's line does not become a hole.
    """
    by_id = {_element_key(el): el for el in elements}

    def element(text: str) -> dict:
        key = _parse_osm_ref(text)
        if key not in by_id:
            raise ValueError(f"{text} is not a golf feature inside this course")
        return by_id[key]

    numbered: dict[tuple[str, int], dict] = {}
    made_lines = []
    for number, spec in enumerate(specs, start=1):
        extra = {"ref": str(number)}
        if "par" in spec:
            extra["par"] = str(spec["par"])
        if "line" in spec:
            line = element(spec["line"])
            numbered[_element_key(line)] = {**line, "tags": {**line.get("tags", {}), **extra}}
            continue
        green = element(spec["green"])
        tee = element(spec["tee"])
        green_centre = _centroid(_element_geom(green))
        tee_points = _element_geom(tee)
        if tee.get("tags", {}).get("golf") == "fairway":
            tee_point = max(tee_points, key=lambda p: _latlon_distance_m(p[0], p[1], *green_centre))
        else:
            tee_point = _centroid(tee_points)
            numbered[_element_key(tee)] = {**tee, "tags": {**tee.get("tags", {}), "ref": str(number)}}
        numbered[_element_key(green)] = {**green, "tags": {**green.get("tags", {}), "ref": str(number)}}
        made_lines.append({
            "type": "way",
            "id": -number,
            "tags": {"golf": "hole", **extra},
            "geometry": [{"lat": lat, "lon": lon} for lat, lon in (tee_point, green_centre)],
        })

    result = []
    dropped = 0
    for el in elements:
        key = _element_key(el)
        if key in numbered:
            result.append(numbered[key])
        elif el.get("tags", {}).get("golf") == "hole":
            dropped += 1
        else:
            result.append(el)
    print(f"  Holes numbered from the course config: {len(specs)}; "
          f"dropped {dropped} hole line(s) not in it", file=sys.stderr)
    return result + made_lines


def group_holes(elements: list) -> dict:
    """
    Returns {hole_number: hole_dict}.

    Strategy (in priority order):
      1. golf=hole relations with members
      2. Elements with ref=N or hole=N tag
      3. Spatial proximity to tee nodes
    """
    elements = _resolve_duplicate_hole_lines(elements)
    holes: dict[int, dict] = {}
    by_id = {(el["type"], el["id"]): el for el in elements}
    assigned = set()

    # ── Strategy 1: hole relations ────────────────────────────────────────────
    hole_rels = [el for el in elements
                 if el["type"] == "relation"
                 and el.get("tags", {}).get("golf") == "hole"]

    for rel in hole_rels:
        tags = rel.get("tags", {})
        num = _parse_hole_num(tags)
        if num is None:
            num = hole_rels.index(rel) + 1

        h = holes.setdefault(num, _empty_hole())
        h["tags"].update(tags)

        for member in rel.get("members", []):
            key = (member["type"], member["ref"])
            el = by_id.get(key)
            if el:
                _classify_into(el, h)
                assigned.add(key)

        # Some OSM hole relations carry their own geometry. Keep it as a
        # usable centerline when members are incomplete or untagged.
        if _element_geom(rel):
            _classify_into(rel, h)

    # ── Strategy 2: ref tags ──────────────────────────────────────────────────
    for el in elements:
        eid = _element_key(el)
        if eid in assigned:
            continue
        numbers = _parse_hole_numbers(el.get("tags", {}))
        # A shared green or fairway belongs to every hole it names, not just
        # the first: both holes need the putting surface.
        for num in numbers:
            _classify_into(el, holes.setdefault(num, _empty_hole()))
        if numbers:
            assigned.add(eid)

    if holes:
        unnumbered_lines = [
            el for el in elements
            if _element_key(el) not in assigned
            and _looks_like_course_hole_line(el)
            and _parse_hole_num(el.get("tags", {})) is None
            and not (el.get("tags", {}).get("ref") or el.get("tags", {}).get("hole"))
        ]
        max_num = max(holes.keys())
        missing = [num for num in range(1, max_num + 1) if num not in holes]
        if max_num == 18 and len(missing) == 1 and len(unnumbered_lines) == 1:
            h = holes.setdefault(missing[0], _empty_hole())
            _classify_into(unnumbered_lines[0], h)
            assigned.add(_element_key(unnumbered_lines[0]))

    # ── Strategy 3: spatial attachment / tee clustering fallback ──────────────
    unassigned = [el for el in elements if _element_key(el) not in assigned]

    if holes:
        all_latlon = []
        for el in elements:
            all_latlon.extend(_element_geom(el))
        if all_latlon:
            origin_lat = sum(p[0] for p in all_latlon) / len(all_latlon)
            origin_lon = sum(p[1] for p in all_latlon) / len(all_latlon)
            _assign_to_existing_holes(unassigned, holes, origin_lat, origin_lon)
            for h in holes.values():
                _put_own_green_first(h, origin_lat, origin_lon)
        return holes

    tee_nodes = [el for el in unassigned if el.get("tags", {}).get("golf") == "tee"]

    if tee_nodes and unassigned:
        # Assign each unassigned element to its nearest tee
        tee_positions = []
        for i, tee in enumerate(tee_nodes, start=max(holes.keys(), default=0)+1):
            geom = _element_geom(tee)
            if geom:
                tee_positions.append((i, geom[0][0], geom[0][1]))

        for el in unassigned:
            geom = _element_geom(el)
            if not geom:
                continue
            el_lat = sum(p[0] for p in geom) / len(geom)
            el_lon = sum(p[1] for p in geom) / len(geom)
            best_num, best_d = 1, float("inf")
            for num, t_lat, t_lon in tee_positions:
                d = _latlon_distance_m(el_lat, el_lon, t_lat, t_lon)
                if d < best_d:
                    best_d, best_num = d, num
            if best_d < 500:
                h = holes.setdefault(best_num, _empty_hole())
                _classify_into(el, h)

    return holes


def _stable_int_seed(*parts) -> int:
    h = hashlib.sha256()
    for part in parts:
        h.update(str(part).encode("utf-8"))
        h.update(b"\0")
    return int.from_bytes(h.digest()[:8], "big")


def _is_wooded_area(el: dict) -> bool:
    tags = el.get("tags", {})
    return tags.get("natural") == "wood" or tags.get("landuse") == "forest"


def _is_scrub(el: dict) -> bool:
    return el.get("tags", {}).get("natural") == "scrub"


def _is_tree_row(el: dict) -> bool:
    return el.get("tags", {}).get("natural") == "tree_row"


def _point_in_element_xz(pt, el: dict, origin_lat: float, origin_lon: float, pad_m: float = 0.0) -> bool:
    pts = _to_xz_list([el], origin_lat, origin_lon)
    if not pts:
        return False
    if len(pts) >= 3:
        return _point_to_polygon_distance_xz(pt, pts) <= pad_m
    if len(pts) == 1:
        return math.hypot(pt[0] - pts[0][0], pt[1] - pts[0][1]) <= pad_m
    return _point_polyline_distance(pt, pts) <= pad_m


def _tree_blocked_by_zone(pt, h: dict, origin_lat: float, origin_lon: float) -> bool:
    for el in h["greens"] + h["bunkers"] + h["waters"]:
        if _point_in_element_xz(pt, el, origin_lat, origin_lon, pad_m=3.0):
            return True
    return False


def _tree_blocked_by_fairway_core(pt, h: dict, line, origin_lat: float, origin_lon: float) -> bool:
    if not line:
        return False
    fw_pts = _to_xz_list(h["fairways"], origin_lat, origin_lon)
    if len(fw_pts) >= 4 and len(line) >= 2:
        width = _fairway_width(fw_pts, line[0], line[-1])
        core = max(8.0, min(18.0, width * 0.45))
    else:
        core = 12.0
    return _point_polyline_distance(pt, line) <= core


def _tree_allowed_for_hole(pt, h: dict, line, origin_lat: float, origin_lon: float) -> bool:
    return not _tree_blocked_by_zone(pt, h, origin_lat, origin_lon) and not _tree_blocked_by_fairway_core(pt, h, line, origin_lat, origin_lon)


def _sample_polyline_points(pts, spacing_m: float = 12.0) -> list[tuple[float, float]]:
    total = _polyline_length(pts)
    if total <= 0.001:
        return []
    count = max(1, min(40, int(total / spacing_m)))
    return _resample_polyline(pts, count)


def _sample_wooded_polygon_trees(el: dict, origin_lat: float, origin_lon: float, seed: int,
                                 m2_per_tree: float, near=None) -> list[tuple[float, float]]:
    """
    Trees standing in a wood or scrub area: one per `m2_per_tree` on a
    jittered grid (even, but not in rows), seeded so every run plants the same
    wood. `near(pt)` keeps only the points it accepts, so a big forest beside a
    course costs only the strip near its holes.
    """
    pts = _to_xz_list([el], origin_lat, origin_lon)
    if len(pts) < 3 or m2_per_tree <= 0.0:
        return []
    minx, minz, maxx, maxz = _aabb(pts)
    spacing = math.sqrt(m2_per_tree)
    rng = random.Random(seed)
    samples = []
    z = minz
    while z < maxz:
        x = minx
        while x < maxx:
            pt = (x + rng.uniform(0.0, spacing), z + rng.uniform(0.0, spacing))
            if (near is None or near(pt)) and _point_in_polygon_xz(pt, pts):
                samples.append(pt)
            x += spacing
        z += spacing
    return samples


def _nearest_hole_for_tree(pt, hole_shapes: dict[int, tuple[list, tuple]]) -> tuple[int | None, float]:
    best_num = None
    best_d = float("inf")
    for num, (line, anchor) in hole_shapes.items():
        d = _point_polyline_distance(pt, line) if line else math.hypot(pt[0] - anchor[0], pt[1] - anchor[1])
        if d < best_d:
            best_num = num
            best_d = d
    return best_num, best_d


def assign_trees_to_holes(holes: dict, tree_elements: list, origin_lat: float, origin_lon: float,
                          course_key: str, tree_config: dict, aerial_trees=None):
    """
    Give each hole the trees standing near it, each with the hole whose line
    it is nearest, up to `max_per_hole` nearest the line: the trees the
    aerial heights show, (x, z, height, crown radius), when there are
    `aerial_trees`; else mapped trees and tree rows, and trees planted
    through mapped woods and scrub (`tree` config). Returns the rest, the
    land's round the holes: those further from every line and past a hole's
    `max_per_hole`.
    """
    reach = float(tree_config["max_distance_from_line_m"])
    hole_shapes = {}
    for num, h in holes.items():
        line = _oriented_hole_line_xz(h, origin_lat, origin_lon)
        if not line:
            line = _to_xz_list(h["fairways"][:1], origin_lat, origin_lon)
        anchor = _hole_anchor_xz(h, origin_lat, origin_lon)
        hole_shapes[num] = (line, anchor)

    def near_a_hole(pt) -> bool:
        return _nearest_hole_for_tree(pt, hole_shapes)[1] <= reach

    points = list(aerial_trees) if aerial_trees is not None else []
    for el in (tree_elements if aerial_trees is None else []):
        tags = el.get("tags", {})
        if el.get("type") == "node" and tags.get("natural") == "tree":
            points.extend(_to_xz_list([el], origin_lat, origin_lon))
        elif _is_tree_row(el):
            pts = _to_xz_list([el], origin_lat, origin_lon)
            if len(pts) >= 2:
                points.extend(_sample_polyline_points(pts))
        elif _is_wooded_area(el):
            seed = _stable_int_seed(course_key, el.get("type"), el.get("id"))
            points.extend(_sample_wooded_polygon_trees(el, origin_lat, origin_lon, seed,
                                                       float(tree_config["wood_m2_per_tree"]), near_a_hole))

    land = []
    for pt in points:
        num, dist = _nearest_hole_for_tree(pt[:2], hole_shapes)
        if num is None or dist > reach:
            land.append(pt)
            continue
        line, _anchor = hole_shapes[num]
        if _tree_allowed_for_hole(pt[:2], holes[num], line, origin_lat, origin_lon):
            holes[num]["trees_abs"].append(pt)

    for num, h in holes.items():
        deduped = []
        seen = set()
        for pt in h["trees_abs"]:
            key = (round(pt[0] / 2.0), round(pt[1] / 2.0))
            if key in seen:
                continue
            seen.add(key)
            deduped.append(pt)
        line = hole_shapes[num][0]
        deduped.sort(key=lambda p: (_point_polyline_distance(p[:2], line) if line else 0.0, p[0], p[1]))
        kept = max(0, int(tree_config["max_per_hole"]))
        h["trees_abs"] = deduped[:kept]
        land.extend(deduped[kept:])
    return land


def _hole_shapes(holes: dict, origin_lat: float, origin_lon: float) -> dict:
    """Each hole's line of play (else its first fairway) and anchor."""
    shapes = {}
    for num, h in holes.items():
        line = _oriented_hole_line_xz(h, origin_lat, origin_lon)
        if not line:
            line = _to_xz_list(h["fairways"][:1], origin_lat, origin_lon)
        shapes[num] = (line, _hole_anchor_xz(h, origin_lat, origin_lon))
    return shapes


def assign_bushes_to_holes(holes: dict, vegetation: list, origin_lat: float, origin_lon: float,
                           course_key: str, tree_config: dict, aerial_bushes=None):
    """
    Give each hole the bushes near it, as the trees: the bushes the aerial
    heights show, (x, z, height, radius), when there are `aerial_bushes`;
    else bushes planted through mapped scrub, the `tree` config's size.
    Each goes to the hole whose line it is nearest, up to
    `max_bushes_per_hole` nearest the line.
    """
    reach = float(tree_config["max_distance_from_line_m"])
    hole_shapes = _hole_shapes(holes, origin_lat, origin_lon)

    def near_a_hole(pt) -> bool:
        return _nearest_hole_for_tree(pt, hole_shapes)[1] <= reach

    points = list(aerial_bushes) if aerial_bushes is not None else []
    for el in (vegetation if aerial_bushes is None else []):
        if _is_scrub(el):
            seed = _stable_int_seed(course_key, "scrub", el.get("type"), el.get("id"))
            points.extend(_sample_wooded_polygon_trees(el, origin_lat, origin_lon, seed,
                                                       float(tree_config["scrub_m2_per_bush"]), near_a_hole))
    for pt in points:
        num, dist = _nearest_hole_for_tree(pt[:2], hole_shapes)
        if num is None or dist > reach:
            continue
        line, _anchor = hole_shapes[num]
        if _tree_allowed_for_hole(pt[:2], holes[num], line, origin_lat, origin_lon):
            holes[num]["bushes_abs"].append(pt)
    for num, h in holes.items():
        line = hole_shapes[num][0]
        h["bushes_abs"].sort(key=lambda p: (_point_polyline_distance(p[:2], line) if line else 0.0, p[0], p[1]))
        h["bushes_abs"] = h["bushes_abs"][:max(0, int(tree_config["max_bushes_per_hole"]))]


def assign_long_grass_to_holes(holes: dict, long_grass: list, origin_lat: float, origin_lon: float, tree_config: dict):
    """Give each mapped meadow, heath or grassland near the holes to the hole
    whose line passes nearest it, as heavy rough."""
    reach = float(tree_config["max_distance_from_line_m"])
    hole_shapes = _hole_shapes(holes, origin_lat, origin_lon)
    for el in long_grass:
        pts = _to_xz_list([el], origin_lat, origin_lon)
        if len(pts) < 3:
            continue
        best_num, best_d = None, float("inf")
        for num, (line, anchor) in hole_shapes.items():
            near = (min(_point_polyline_distance(p, line) for p in pts) if line
                    else min(math.hypot(p[0] - anchor[0], p[1] - anchor[1]) for p in pts))
            if _point_in_polygon_xz(anchor, pts):
                near = 0.0
            if near < best_d:
                best_num, best_d = num, near
        if best_num is not None and best_d <= reach:
            holes[best_num]["long_grass"].append(el)


def _bush_json(pt, tee_x: float, tee_z: float, tree_config: dict) -> dict:
    """A hole file's bush at `pt`: (x, z) in the `tree` config's bush size,
    or (x, z, height, radius) as the aerial heights measured it."""
    position = [_r(pt[0] - tee_x), 0.0, _r(pt[1] - tee_z)]
    if len(pt) == 2:
        return {"position": position, "radius": float(tree_config["bush_radius"]),
                "height": float(tree_config["bush_height"])}
    return {"position": position, "radius": _r(pt[3]), "height": _r(pt[2])}


# ── Hole → JSON ───────────────────────────────────────────────────────────────

def _r(v): return round(v, 2)


def _tree_json(pt, tee_x: float, tee_z: float, tree_config: dict, aerial_trees: dict | None) -> dict:
    """A hole file's tree at `pt`: (x, z) in the `tree` config's shape, or
    (x, z, height, crown radius, species) as the aerial heights measured it,
    its crown as wide as it is long."""
    position = [_r(pt[0] - tee_x), 0.0, _r(pt[1] - tee_z)]
    if len(pt) == 2:
        return {"position": position,
                "trunk_radius": float(tree_config["trunk_radius"]), "trunk_height": float(tree_config["trunk_height"]),
                "leaf_radius": float(tree_config["leaf_radius"]), "leaf_height": float(tree_config["leaf_height"])}
    height = pt[2]
    trunk = height * float(aerial_trees["trunk_share"])
    crown = max(float(aerial_trees["least_crown_radius_meters"]), 0.5 * (height - trunk))
    tree = {"position": position, "trunk_radius": _r(crown * float(aerial_trees["trunk_radius_per_crown"])),
            "trunk_height": _r(trunk), "leaf_radius": _r(crown), "leaf_height": _r(height - trunk)}
    if len(pt) >= 5:
        tree["species"] = pt[4]
    return tree


def _int_tag(value):
    """Parse an OSM tag that should be a small integer, tolerating junk."""
    if value is None:
        return None
    m = re.match(r"\s*(\d{1,2})", str(value))
    return int(m.group(1)) if m else None


def _join_ways(parts: list[list]) -> list[list]:
    """Chain way segments that share end points into as few polylines as possible."""
    parts = [list(part) for part in parts if len(part) >= 2]
    chains = []
    while parts:
        chain = parts.pop(0)
        grown = True
        while grown and chain[0] != chain[-1]:
            grown = False
            for i, part in enumerate(parts):
                if part[0] == chain[-1]:
                    chain += part[1:]
                elif part[-1] == chain[-1]:
                    chain += part[-2::-1]
                elif part[-1] == chain[0]:
                    chain = part[:-1] + chain
                elif part[0] == chain[0]:
                    chain = part[:0:-1] + chain
                else:
                    continue
                parts.pop(i)
                grown = True
                break
        chains.append(chain)
    return chains


def _element_shapes_xz(el: dict, origin_lat: float, origin_lon: float) -> list[tuple[list, bool]]:
    """
    (points in local metres, closed) for each shape of an area element: the
    way itself, or a multipolygon relation's outer members joined into rings
    (its inner rings are islands, which a zone cannot have). A water way that
    does not close is a stream drawn as a line.
    """
    if el["type"] == "relation":
        parts = [[(pt["lat"], pt["lon"]) for pt in member.get("geometry", [])]
                 for member in el.get("members", []) if member.get("role", "outer") in ("", "outer")]
    else:
        parts = [_element_geom(el)]
    shapes = []
    for chain in _join_ways(parts):
        closed = len(chain) >= 4 and chain[0] == chain[-1]
        pts = [_latlon_to_xz(lat, lon, origin_lat, origin_lon) for lat, lon in (chain[:-1] if closed else chain)]
        shapes.append((pts, closed))
    return shapes


def _material_zones(h: dict, origin_lat: float, origin_lon: float, tee_xz: tuple[float, float],
                    zone_config: dict) -> list[dict]:
    """The hole's green, bunker, water and fairway outlines as zones relative
    to the tee: simplified, grown to their least area, streams as strips and
    close bunkers joined (osm_outline.py)."""
    tolerance = float(zone_config["simplify_meters"])
    rings = {"green": [], "bunker": [], "water": [], "fairway": []}
    for zone_type, elements in (("green", h["greens"]), ("bunker", h["bunkers"]), ("water", h["waters"]),
                                ("fairway", h["fairways"])):
        min_area = float(zone_config["min_area"].get(zone_type, 0.0))
        for el in elements:
            for pts, closed in _element_shapes_xz(el, origin_lat, origin_lon):
                if closed and len(pts) >= 3:
                    rings[zone_type].append(osm_outline.with_min_area(osm_outline.simplify(pts, tolerance), min_area))
                elif zone_type == "water" and len(pts) >= 2:
                    rings[zone_type] += osm_outline.stream_pieces(pts, float(zone_config["stream_half_width"]),
                                                                  float(zone_config["stream_piece_length"]))
                elif zone_type != "fairway":
                    print(f"  [warn] {_format_osm_ref(el)}: a {zone_type} that is not an area; left out",
                          file=sys.stderr)
    rings["bunker"] = osm_outline.join_close(rings["bunker"], float(zone_config["bunker_join_gap"]),
                                             float(zone_config["bunker_join_cell"]), tolerance)
    return [osm_outline.zone_json(zone_type, ring, tee_xz) for zone_type, found in rings.items() for ring in found]


def _rings_overlap(a, b) -> bool:
    """Whether two outlines share ground: a corner of one inside the other."""
    return (any(osm_outline.point_in_polygon(p, b) for p in a)
            or any(osm_outline.point_in_polygon(p, a) for p in b))


def _hole_way_ref(h: dict) -> str | None:
    """"way/123" for the OSM hole way the hole's line comes from; None for none or a made one."""
    lines = [el for el in h["lines"] if len(_element_geom(el)) >= 2]
    if not lines:
        return None
    line = max(lines, key=lambda el: sum(_latlon_distance_m(*a, *b) for a, b in
                                          zip(_element_geom(el), _element_geom(el)[1:])))
    return _format_osm_ref(line) if line.get("id", -1) > 0 else None


def hole_to_json(hole_num: int, h: dict, origin_lat: float, origin_lon: float,
                 course_id: str, config: dict | None = None,
                 elevation: "osm_elevation.ElevationSampler | None" = None,
                 roughs=(), aerial=None) -> dict:
    """The hole file for hole `hole_num` from its OSM elements `h`; `roughs`
    are the course's mapped rough (rings, metres from the origin), `aerial`
    its ground cover from aerial data (_make_aerial), or None."""
    config = config or DEFAULT_CONFIG
    tree_config = config.get("tree", {})
    hole_config = config.get("hole", {})

    line_pts = _oriented_hole_line_xz(h, origin_lat, origin_lon)

    # ── pin position ──────────────────────────────────────────────────────────
    # Resolved before the tee, because picking the right tee box needs to know
    # which end of the hole the green is at.
    pin_x, pin_z = None, None

    if h["pins"]:
        geom = _element_geom(h["pins"][0])
        if geom:
            pin_x, pin_z = _latlon_to_xz(geom[0][0], geom[0][1], origin_lat, origin_lon)

    if pin_x is None and h["greens"]:
        gpts = _to_xz_list(h["greens"][:1], origin_lat, origin_lon)
        if gpts:
            pin_x, pin_z = _centroid(gpts)

    if pin_x is None and line_pts:
        pin_x, pin_z = line_pts[-1]

    # ── tee position ──────────────────────────────────────────────────────────
    pin_hint = (pin_x, pin_z) if pin_x is not None else None
    tee_xz = _select_tee_xz(h, line_pts, pin_hint, origin_lat, origin_lon)

    if tee_xz is None:
        if line_pts:
            tee_xz = line_pts[0]
        elif h["fairways"]:
            fw_all = _to_xz_list(h["fairways"], origin_lat, origin_lon)
            tee_xz = min(fw_all, key=lambda p: math.hypot(p[0], p[1])) if fw_all else None
        if tee_xz is None:
            print(f"  [warn] hole {hole_num}: no tee, using course origin", file=sys.stderr)
            tee_xz = (0.0, 0.0)

    tee_x, tee_z = tee_xz

    if pin_x is None:
        print(f"  [warn] hole {hole_num}: no pin/green, estimating 100m ahead", file=sys.stderr)
        pin_x, pin_z = tee_x, tee_z + 100.0

    # ── fairway spline ────────────────────────────────────────────────────────
    fw_pts = _to_xz_list(h["fairways"], origin_lat, origin_lon)
    pin_xz = (pin_x, pin_z)

    ctrl_xz, width, rough_width, ctrl_source = _hole_centerline(
        h, line_pts, fw_pts, tee_xz, pin_xz, hole_config)
    if ctrl_source == "straight" and not h["fairways"]:
        print(f"  [warn] hole {hole_num}: no fairway or hole way, using straight spline",
              file=sys.stderr)

    # ── elevation ─────────────────────────────────────────────────────────────
    # The land decides the height on a hole: the course world's ground grid
    # carries it, and a hole's own heights only lift it (touch-ups in the
    # hole editor), so an imported hole is flat. Only the tee's height is
    # kept, to place the hole start.
    tee_elevation = None
    if elevation is not None:
        sample = elevation.elevation(*_xz_to_latlon(tee_x, tee_z, origin_lat, origin_lon))
        tee_elevation = round(sample, 2) if sample is not None else None

    # Control points relative to this hole's tee (which is [0,0,0])
    def rel_xyz(xz): return [_r(xz[0]-tee_x), 0.0, _r(xz[1]-tee_z)]

    # ── material zones ────────────────────────────────────────────────────────
    # Every green, bunker, water and fairway polygon becomes its outline
    # (osm_outline.py). A double green shared by two holes is emitted whole
    # for both.
    zone_config = config.get("zones", DEFAULT_CONFIG["zones"])
    zones = _material_zones(h, origin_lat, origin_lon, (tee_x, tee_z), zone_config)
    # OSM sometimes maps a pin but no green (Kalø's 11th). A hole needs
    # something to putt on: a circle at the pin stands in, and the
    # verification flags it so it is drawn properly in the editor.
    made_green = not any(zone["type"] == "green" for zone in zones)
    if made_green:
        radius = float(zone_config.get("missing_green_radius", 10.0))
        zones.insert(0, osm_outline.zone_json("green", osm_outline.circle(pin_xz, radius), (tee_x, tee_z)))

    # ── par and name ──────────────────────────────────────────────────────────
    # h["tags"] is every tag of every element on the hole merged together, so
    # reading par or name straight out of it can pick up a bunker's name or a
    # neighbouring feature's par. The hole way is the element that actually
    # describes the hole, so ask it first.
    hole_tags = {}
    for el in h["lines"]:
        hole_tags.update(el.get("tags", {}))

    par = _int_tag(hole_tags.get("par")) or _int_tag(h["tags"].get("par")) or 0
    if not (3 <= par <= 6):
        dist = max(math.hypot(pin_x-tee_x, pin_z-tee_z), _polyline_length(ctrl_xz))
        par = 3 if dist < 200 else (4 if dist < 430 else 5)

    # What OSM leaves out comes from the aerial photos where they cover the
    # course: a fairway, and bunkers and ponds clear of OSM's.
    from_aerial = {"fairways": [], "bunkers": [], "waters": []}
    if aerial is not None:
        import osm_aerial
        from_aerial = osm_aerial.hole_cover(aerial, ctrl_xz, aerial.rules)
    tolerance = float(zone_config["simplify_meters"])
    added = {"bunker": 0, "water": 0}
    for zone_type, rings in (("bunker", from_aerial["bunkers"]), ("water", from_aerial["waters"])):
        osm_rings = [[(x + tee_x, z + tee_z) for x, z in zone["outline"]] for zone in zones if zone["type"] == zone_type]
        for ring in rings:
            if not any(_rings_overlap(ring, other) for other in osm_rings):
                ring = osm_outline.with_min_area(osm_outline.simplify(ring, tolerance),
                                                 float(zone_config["min_area"].get(zone_type, 0.0)))
                zones.append(osm_outline.zone_json(zone_type, ring, (tee_x, tee_z)))
                added[zone_type] += 1

    # Heavy rough: the mapped meadows, heaths and grassland near the hole,
    # and the photos' long grass clear of them.
    long_rings = []
    for el in h.get("long_grass", []):
        for pts, closed in _element_shapes_xz(el, origin_lat, origin_lon):
            if closed and len(pts) >= 3:
                long_rings.append(osm_outline.simplify(pts, tolerance))
    for ring in from_aerial.get("heavy_roughs", []):
        if not any(_rings_overlap(ring, other) for other in long_rings):
            long_rings.append(osm_outline.simplify(ring, tolerance))
    for ring in long_rings:
        if len(ring) >= 3:
            zones.append(osm_outline.zone_json("heavy_rough", ring, (tee_x, tee_z)))

    # A hole OSM maps without a fairway takes the photos', else one from
    # real design numbers along its line, round the course's mapped rough;
    # the audit lists it, as mapping it is better.
    fairway = "osm" if any(zone["type"] == "fairway" for zone in zones) else "none"
    if fairway == "none" and from_aerial["fairways"]:
        for ring in from_aerial["fairways"]:
            zones.append(osm_outline.zone_json("fairway", osm_outline.simplify(ring, tolerance), (tee_x, tee_z)))
        fairway = "aerial"
    if fairway == "none":
        made = osm_outline.generated_fairway(ctrl_xz, par, config.get("generated_fairway", DEFAULT_CONFIG["generated_fairway"]),
                                             roughs)
        for ring in made:
            zones.append(osm_outline.zone_json("fairway", osm_outline.simplify(ring, float(zone_config["simplify_meters"])),
                                               (tee_x, tee_z)))
        if made:
            fairway = "generated"

    name = hole_tags.get("name") or f"Hole {hole_num}"
    if _parse_hole_numbers({"name": name}):
        # A name that is only a hole number ("#17", "3/15") is a label, not a
        # name; the generated "Hole 17" reads better in the HUD.
        name = f"Hole {hole_num}"

    trees = [_tree_json(pt, tee_x, tee_z, tree_config, aerial.rules["trees"] if aerial is not None else None)
             for pt in h.get("trees_abs", [])]
    bushes = [_bush_json(pt, tee_x, tee_z, tree_config) for pt in h.get("bushes_abs", [])]

    return {
        "id": f"{course_id}_h{hole_num:02d}",
        "name": name,
        "par": par,
        "tee": [0.0, 0.0, 0.0],
        "pin": [_r(pin_x-tee_x), 0.0, _r(pin_z-tee_z)],
        "spline": {
            "control_points": [rel_xyz(p) for p in ctrl_xz],
            "width": width,
            "rough_width": rough_width
        },
        "material_zones": zones,
        "trees": trees,
        "bushes": bushes,
        # Provenance. Keeps the hole traceable back to the map it came from,
        # lets a re-import be compared against the previous one, and gives
        # verify_osm_import.py real coordinates to check the projection
        # against without sharing any code with it.
        "source": {
            "type": "osm",
            "tee_latlon": [round(c, 7) for c in _xz_to_latlon(tee_x, tee_z, origin_lat, origin_lon)],
            "pin_latlon": [round(c, 7) for c in _xz_to_latlon(pin_x, pin_z, origin_lat, origin_lon)],
            "centerline": ctrl_source,
            "elevation": elevation.dataset if elevation is not None else None,
            # The tee's DEM height above sea level: the course world places
            # hole starts at these heights relative to hole 1's.
            "tee_elevation": tee_elevation,
            # The OSM way this hole's line of play came from, if any.
            "hole_way": _hole_way_ref(h),
            # Where the fairway came from: "osm", "aerial" photos, "generated"
            # from design numbers, or "none".
            "fairway": fairway,
            # The aerial source read for the ground cover, and the bunkers and
            # ponds it added to OSM's.
            "aerial": aerial.layers.source if aerial is not None else None,
            "aerial_bunkers": added["bunker"],
            "aerial_waters": added["water"],
            # True when OSM has no green for this hole and a circle at the pin stands in.
            "made_green": made_green
        }
    }


def _hole_json_path_length(h_json: dict) -> float:
    pts = [(p[0], p[2]) for p in h_json.get("spline", {}).get("control_points", [])]
    return _polyline_length(pts)


def _scale_warnings(h_json: dict) -> list[str]:
    pin = h_json.get("pin", [0.0, 0.0, 0.0])
    direct = math.hypot(pin[0], pin[2])
    path = _hole_json_path_length(h_json)
    width = h_json.get("spline", {}).get("width", 0.0)
    warnings = []
    if direct < 45.0 or direct > 680.0:
        warnings.append(f"tee-to-pin distance {direct:.0f}m is suspicious")
    if path < 45.0 or path > 780.0:
        warnings.append(f"spline path {path:.0f}m is suspicious")
    if direct > 0 and path / direct > 2.2:
        warnings.append(f"spline path is {path / direct:.1f}x direct distance")
    if width < 6.0 or width > 85.0:
        warnings.append(f"fairway width {width:.1f}m is suspicious")
    return warnings


# ── CLI ───────────────────────────────────────────────────────────────────────

def _hole_world_anchors(h_json: dict, origin_lat: float, origin_lon: float) -> tuple[tuple[float, float], tuple[float, float]]:
    """
    (tee, pin) of a generated hole in the course's shared coordinates.

    Read back from the hole JSON itself, so the course world's hole start is
    exactly the tee the hole is built from. Picking a tee again here chose a
    different tee box than hole_to_json on holes with several, and the game,
    which puts the hole's tee on its start, moved the whole hole by the gap:
    Mollerup's 4th started 300 m away beside the 1st.
    """
    tee_xz = _latlon_to_xz(*h_json["source"]["tee_latlon"], origin_lat, origin_lon)
    pin = h_json["pin"]
    return tee_xz, (tee_xz[0] + pin[0], tee_xz[1] + pin[2])


def _hole_fairway_corridor(h: dict,
                           tee_xz: tuple[float, float],
                           pin_xz: tuple[float, float],
                           origin_lat: float,
                           origin_lon: float,
                           config: dict) -> dict:
    hole_config = config.get("hole", {})
    world_config = config.get("world", {})
    fw_pts = _to_xz_list(h["fairways"], origin_lat, origin_lon)
    if len(fw_pts) >= 4:
        line = _fairway_centerline(fw_pts, tee_xz, pin_xz, n=8)
        width = _fairway_width(fw_pts, tee_xz, pin_xz)
    else:
        line = _oriented_hole_line_xz(h, origin_lat, origin_lon)
        if len(line) < 2:
            line = [tee_xz, pin_xz]
        width = float(hole_config.get("fallback_width", 20.0))

    clearance = float(world_config.get("fairway_avoidance_clearance", 8.0))
    return {
        "line": line,
        "radius": max(8.0, width * 0.5 + clearance),
        "width": width,
    }


def _polyline_direction(line: list[tuple[float, float]], from_start: bool) -> tuple[float, float]:
    if len(line) < 2:
        return (0.0, 1.0)
    indices = range(0, len(line) - 1) if from_start else range(len(line) - 2, -1, -1)
    for i in indices:
        a, b = line[i], line[i + 1]
        dx, dz = b[0] - a[0], b[1] - a[1]
        length = math.hypot(dx, dz)
        if length > 0.001:
            return (dx / length, dz / length)
    return (0.0, 1.0)


def _offset_from_fairway(point: tuple[float, float],
                         corridor: dict,
                         side: float,
                         from_start: bool,
                         extra_offset: float) -> tuple[float, float]:
    dx, dz = _polyline_direction(corridor.get("line", []), from_start)
    px, pz = -dz * side, dx * side
    offset = float(corridor.get("radius", 16.0)) + extra_offset
    return (point[0] + px * offset, point[1] + pz * offset)


def _route_overlaps_fairway(pts: list[tuple[float, float]],
                            fairway_corridors: list[dict],
                            sample_spacing: float = 4.0) -> bool:
    if not pts or not fairway_corridors:
        return False
    sample_count = max(2, min(120, int(max(1.0, _polyline_length(pts)) / sample_spacing) + 1))
    samples = pts + _resample_polyline(pts, sample_count)
    for sample in samples:
        for corridor in fairway_corridors:
            if _point_polyline_distance(sample, corridor.get("line", [])) <= float(corridor.get("radius", 0.0)):
                return True
    return False


def _xyz_from_xz(pt: tuple[float, float]) -> list[float]:
    return [_r(pt[0]), 0.0, _r(pt[1])]


def _path_polyline(el: dict, origin_lat: float, origin_lon: float) -> list[tuple[float, float]]:
    pts = _to_xz_list([el], origin_lat, origin_lon)
    if len(pts) < 2:
        return []
    deduped = [pts[0]]
    for pt in pts[1:]:
        if math.hypot(pt[0] - deduped[-1][0], pt[1] - deduped[-1][1]) >= 0.25:
            deduped.append(pt)
    return deduped if len(deduped) >= 2 and _polyline_length(deduped) >= 5.0 else []


def fitness_skill_id_for_world() -> str:
    return "fitness"


def _path_near_holes(pts: list[tuple[float, float]], hole_anchors: list[dict], max_distance: float) -> bool:
    if not hole_anchors:
        return True
    route_refs = []
    for anchor in hole_anchors:
        route_refs.append(anchor["start_xz"])
        route_refs.append(anchor["return_xz"])
    return any(_point_polyline_distance(ref, pts) <= max_distance for ref in route_refs)


def _osm_walking_shortcuts(path_elements: list,
                           origin_lat: float,
                           origin_lon: float,
                           hole_anchors: list[dict],
                           fairway_corridors: list[dict],
                           config: dict) -> list[dict]:
    """OSM's footpaths near the holes, clear of the fairways, as walking
    shortcuts (tooling-only metadata)."""
    shortcuts = []
    world_config = config.get("world", {})
    max_distance = float(world_config.get("max_path_distance_from_holes", 75.0))
    max_shortcut_length = float(world_config.get("max_shortcut_length", 180.0))
    shortcut_width = float(world_config.get("shortcut_width", 2.0))
    max_shortcut_count = int(world_config.get("max_shortcut_count", 12))
    for el in path_elements:
        if _is_cart_path(el):
            continue
        pts = _path_polyline(el, origin_lat, origin_lon)
        if not pts or not _path_near_holes(pts, hole_anchors, max_distance):
            continue
        if _route_overlaps_fairway(pts, fairway_corridors) or _polyline_length(pts) > max_shortcut_length:
            continue
        tags = el.get("tags", {})
        shortcuts.append({
            "id": f"shortcut_{el.get('type', 'way')}_{el.get('id')}",
            "surface": tags.get("surface", "dirt"),
            "width": shortcut_width,
            "source": "osm",
            "osm_ref": f"{el.get('type', '?')}/{el.get('id', '?')}",
            "required_skill_id": fitness_skill_id_for_world(),
            "required_level": 2,
            "polyline": [_xyz_from_xz(pt) for pt in pts]
        })
    shortcuts.sort(key=lambda route: _polyline_length([(pt[0], pt[2]) for pt in route.get("polyline", [])]))
    if max_shortcut_count >= 0:
        shortcuts = shortcuts[:max_shortcut_count]
    return shortcuts


def _is_cart_path(el: dict) -> bool:
    """A way carts drive on: golf=cartpath, or a service road or track."""
    tags = el.get("tags", {})
    return tags.get("golf") == "cartpath" or tags.get("highway") in ("service", "track")


def _osm_cart_path_lines(path_elements: list, origin_lat: float, origin_lon: float) -> list[dict]:
    """Every path OSM maps in the course (its cart paths, service roads,
    tracks and footpaths), as osm_cart_paths.build_network takes them."""
    out = []
    for el in path_elements:
        pts = _path_polyline(el, origin_lat, origin_lon)
        if not pts:
            continue
        surface = el.get("tags", {}).get("surface")
        out.append({"line": pts, "ref": f"{el.get('type', '?')}/{el.get('id', '?')}",
                    "surface": "asphalt" if surface in ("asphalt", "paved", "concrete") else "gravel",
                    "cartpath": el.get("tags", {}).get("golf") == "cartpath"})
    return out


def _cart_path_holes(holes: dict, hole_jsons: dict, origin_lat: float, origin_lon: float) -> list[dict]:
    """Each hole, in play order, as osm_cart_paths.build_network takes it: its
    tee, pin and line, and its zones and OSM tees as rings in course metres."""
    out = []
    for num in sorted(holes):
        h_json = hole_jsons[num]
        tee, pin = _hole_world_anchors(h_json, origin_lat, origin_lon)
        rings = {"greens": [], "bunkers": [], "waters": [], "fairways": []}
        # Heavy rough is grass a cart crosses like the rough.
        for zone in h_json["material_zones"]:
            if zone["type"] + "s" in rings:
                rings[zone["type"] + "s"].append([(x + tee[0], z + tee[1]) for x, z in zone["outline"]])
        tees = [pts for el in holes[num]["tees"] for pts, closed in _element_shapes_xz(el, origin_lat, origin_lon)
                if closed and len(pts) >= 3]
        line = [(p[0] + tee[0], p[2] + tee[1]) for p in h_json["spline"]["control_points"]]
        out.append({"tee": tee, "pin": pin, "par": h_json["par"], "line": line if len(line) >= 2 else [tee, pin],
                    "tees": tees, **rings})
    return out


def _collectible_candidates(course_id: str,
                            spawn: tuple[float, float],
                            hole_anchors: list[dict]) -> list[dict]:
    collectibles = [
        {
            "id": f"{course_id}_clubhouse_token",
            "kind": "range_token",
            "position": _xyz_from_xz((spawn[0] + 2.0, spawn[1] + 2.0)),
            "interaction_radius": 3.0,
            "repeatable": True,
            "repeatable_cooldown_holes": 1,
            "reward": {
                "skill_xp": {"fitness": 5}
            }
        }
    ]

    if hole_anchors:
        first = hole_anchors[0]["start_xz"]
        collectibles.append({
            "id": f"{course_id}_lost_ball_01",
            "kind": "lost_ball",
            "position": _xyz_from_xz(((spawn[0] + first[0]) * 0.5, (spawn[1] + first[1]) * 0.5)),
            "interaction_radius": 3.0,
            "repeatable": False,
            "reward": {
                "skill_xp": {"fitness": 12},
                "world_flag": f"{course_id}_found_lost_ball_01"
            }
        })

    if len(hole_anchors) >= 2:
        a = hole_anchors[0]["return_xz"]
        b = hole_anchors[1]["start_xz"]
        collectibles.append({
            "id": f"{course_id}_fitness_cache_01",
            "kind": "cache",
            "position": _xyz_from_xz(((a[0] + b[0]) * 0.5, (a[1] + b[1]) * 0.5)),
            "interaction_radius": 3.0,
            "repeatable": False,
            "requirement": {
                "skill_id": "fitness",
                "min_level": 2
            },
            "reward": {
                "skill_xp": {"fitness": 20},
                "world_flag": f"{course_id}_found_fitness_cache_01"
            }
        })

    return collectibles


def clubhouse_xz(elements: list, origin_lat: float, origin_lon: float) -> tuple[float, float] | None:
    """The middle of the course's golf=clubhouse, None when OSM maps none."""
    for el in elements:
        if el.get("tags", {}).get("golf") == "clubhouse":
            pts = _to_xz_list([el], origin_lat, origin_lon)
            if pts:
                return _centroid(pts)
    return None


def course_world_to_json(course_id: str,
                         course_name: str,
                         course_el: dict,
                         holes: dict,
                         path_elements: list,
                         origin_lat: float,
                         origin_lon: float,
                         hole_jsons: dict,
                         config: dict | None = None,
                         fences: list | None = None,
                         aerial_paths: list | None = None,
                         clubhouse: tuple[float, float] | None = None,
                         stop_places: list | None = None,
                         land_trees: list | None = None) -> dict:
    """
    `hole_jsons` maps hole number to its generated hole JSON; `fences` are
    the course world's fences (fences_to_json); `aerial_paths` the cells the
    aerial photos read as path (osm_aerial.paths), None without them;
    `clubhouse` where its path starts, None where OSM maps none; `stop_places`
    the car parks and roads the bus stop may be on (_fetch_stop_places);
    `land_trees` the course world's trees, round the holes. Each hole
    start is that hole's tee, at its height (source.tee_elevation) relative
    to the first hole's tee, which sits at y = 0; holes without a height stay
    at 0.
    """
    config = config or DEFAULT_CONFIG
    world_config = config.get("world", {})
    hole_anchors = []
    fairway_corridors = []
    for output_index, hole_num in enumerate(sorted(holes.keys())):
        tee_xz, pin_xz = _hole_world_anchors(hole_jsons[hole_num], origin_lat, origin_lon)
        corridor = _hole_fairway_corridor(holes[hole_num], tee_xz, pin_xz, origin_lat, origin_lon, config)
        extra_offset = float(world_config.get("fallback_road_extra_offset", 8.0))
        hole_anchors.append({
            "hole_num": hole_num,
            "hole_index": output_index,
            "start_xz": tee_xz,
            "return_xz": pin_xz,
            "road_start_xz": _offset_from_fairway(tee_xz, corridor, 1.0, True, extra_offset),
        })
        fairway_corridors.append(corridor)

    if hole_anchors:
        first = hole_anchors[0]
        dx, dz = _polyline_direction(fairway_corridors[0].get("line", []), True) if fairway_corridors else (0.0, 1.0)
        road_start = first["road_start_xz"]
        spawn = (road_start[0] - dx * 18.0, road_start[1] - dz * 18.0)
    else:
        spawn = (0.0, 0.0)

    shortcuts = _osm_walking_shortcuts(path_elements, origin_lat, origin_lon, hole_anchors, fairway_corridors, config)
    cart_holes = _cart_path_holes(holes, hole_jsons, origin_lat, origin_lon)
    stop = _bus_stop(cart_holes, hole_jsons, path_elements, stop_places or [], fences or [], land_trees or [],
                     origin_lat, origin_lon, config) if cart_holes else None
    if cart_holes and stop is None:
        print("  [error] no clear bus stop on a car park or service road near the first tee", file=sys.stderr)
    cart_roads = osm_cart_paths.build_network(cart_holes, _osm_cart_path_lines(path_elements, origin_lat, origin_lon),
                                              aerial_paths, clubhouse, config["cart_paths"], stop)

    tee_elevations = {num: h_json["source"].get("tee_elevation") for num, h_json in hole_jsons.items()}
    tee_elevations = {num: height for num, height in tee_elevations.items() if height is not None}
    base_elevation = tee_elevations.get(hole_anchors[0]["hole_num"], 0.0) if hole_anchors else 0.0
    hole_starts = []
    for anchor in hole_anchors:
        start_position = _xyz_from_xz(anchor["start_xz"])
        if anchor["hole_num"] in tee_elevations:
            start_position[1] = _r(tee_elevations[anchor["hole_num"]] - base_elevation)
        hole_starts.append({
            "id": f"hole_{anchor['hole_num']:02d}_start",
            "hole_index": anchor["hole_index"],
            "position": start_position,
            "interaction_radius": float(world_config.get("hole_start_interaction_radius", 4.0))
        })

    world = {
        "id": course_id,
        "name": course_name,
        "source": {
            "type": "osm",
            "osm_ref": _format_osm_ref(course_el)
        },
        "projection": {
            "type": "equirectangular",
            "origin_lat": origin_lat,
            "origin_lon": origin_lon,
            "units": "meters"
        },
        "spawn": {
            "id": "clubhouse_spawn",
            "position": _xyz_from_xz(spawn),
            "radius": 5.0
        },
        "hole_starts": hole_starts,
        "cart_roads": cart_roads,
        "fences": fences or [],
        "trees": land_trees or [],
        "walking_shortcuts": shortcuts,
        "collectibles": _collectible_candidates(course_id, spawn, hole_anchors),
        "spawn_zones": [
            {"id": "road_collectibles", "kind": "collectible", "near": "cart_roads", "count": 8},
            {"id": "tree_signs", "kind": "sign", "near": "trees", "count": 4},
            {"id": "clubhouse_npcs", "kind": "npc", "near": "spawn", "count": 2}
        ],
        "interactables": [
            {
                "id": "clubhouse_notice",
                "kind": "sign",
                "position": _xyz_from_xz((spawn[0] + 3.0, spawn[1] + 1.5)),
                "interaction_radius": 3.0,
                "content_id": "clubhouse_notice"
            }
        ]
    }
    if stop is not None:
        world["bus_stop"] = osm_bus_stop.stop_json(stop)
    return world


def _make_elevation_sampler(args, config: dict, origin_lat: float, origin_lon: float):
    """
    The DEM sampler for this course: the Danish lidar model where it covers
    the course, else Terrarium; None when elevation is disabled. Its
    `ground_cell_size` is the ground grid's cell.
    """
    elevation_config = config.get("elevation", {})
    if args.no_elevation or not elevation_config.get("enabled", True):
        print("  Elevation sampling disabled; the ground will be flat.", file=sys.stderr)
        return None

    if osm_dhm.in_coverage(origin_lat, origin_lon):
        token = osm_dhm.read_token()
        if token is None:
            raise SystemExit(f"This course is in Denmark, whose heights come from the Danish Elevation Model. "
                             f"Put a Dataforsyningen token (free at dataforsyningen.dk) in "
                             f"{osm_dhm.TOKEN_FILE.name} next to osm_dhm.py or in {osm_dhm.TOKEN_ENV}, "
                             f"or import with --no-elevation.")
        dhm_config = elevation_config.get("dhm", {})
        sampler = osm_dhm.DhmSampler(token, cache_dir=_CACHE_DIR,
                                     pixel_size=float(dhm_config.get("pixel_size", 1.0)),
                                     refresh=_CACHE_REFRESH)
        sampler.ground_cell_size = float(dhm_config.get("ground_cell_size", 2.0))
    else:
        terrarium_config = elevation_config.get("terrarium", {})
        sampler = osm_elevation.ElevationSampler(cache_dir=_CACHE_DIR,
                                                 zoom=int(terrarium_config.get("zoom", osm_elevation.DEFAULT_ZOOM)),
                                                 refresh=_CACHE_REFRESH)
        sampler.ground_cell_size = float(terrarium_config.get("ground_cell_size", 20.0))
    print(f"  Sampling elevation from {sampler.description}", file=sys.stderr)
    return sampler


AERIAL_SOURCES = ("aerial_dk",)


def _world_box(holes: dict, origin_lat: float, origin_lon: float, config: dict) -> tuple[float, float, float, float]:
    """The box the course's land and aerial reading cover (osm_ground.world_box)."""
    pts = [p for h in holes.values()
           for p in _to_xz_list(h["lines"] + h["tees"] + h["greens"] + h["fairways"], origin_lat, origin_lon)]
    return osm_ground.world_box(pts, float(config["ground"]["margin"]))


def _make_aerial(args, config: dict, holes: dict, origin_lat: float, origin_lon: float,
                 box: tuple[float, float, float, float]):
    """The course's ground cover from the aerial source covering it, read
    over `box` (osm_aerial.Cover, its rules on it as `rules`); None where
    none does, or with --no-aerial."""
    aerial_config = config["aerial"]
    if args.no_aerial or not aerial_config["enabled"]:
        return None
    for name in AERIAL_SOURCES:
        source = importlib.import_module(name)
        if not source.in_coverage(origin_lat, origin_lon):
            continue
        if not source.available():
            print(f"  [warn] {source.DESCRIPTION} needs its token; importing without aerial data", file=sys.stderr)
            return None
        import osm_aerial
        rules = _deep_merge(_deep_merge({}, aerial_config), aerial_config.get("sources", {}).get(source.NAME, {}))
        print(f"  Reading {source.DESCRIPTION} over {box[2] - box[0]:.0f} x {box[3] - box[1]:.0f} m", file=sys.stderr)
        layers = source.layers(lambda x, z: _xz_to_latlon(x, z, origin_lat, origin_lon), box,
                               float(rules["cell_meters"]), _CACHE_DIR, _CACHE_REFRESH)
        lines = [_oriented_hole_line_xz(h, origin_lat, origin_lon) for h in holes.values()]
        return osm_aerial.Cover(layers, rules, [line for line in lines if len(line) >= 2])
    return None


def _course_air(sampler, origin_lat: float, origin_lon: float, config: dict) -> dict:
    """The course file's air: its height above sea level at the origin, and its climate."""
    height = sampler.elevation(origin_lat, origin_lon) if sampler is not None else None
    air = {"elevation_meters": round(height) if height is not None else 0}
    air.update(config["air"])
    return air


def _report_elevation(sampler) -> None:
    if sampler is not None:
        print(f"→ Elevation: {sampler.tiles_downloaded} tile(s) downloaded, "
              f"{sampler.tiles_from_cache} from the cache", file=sys.stderr)


def _course_ground(world: dict, sampler, origin_lat: float, origin_lon: float, config: dict,
                   box: tuple[float, float, float, float]) -> dict:
    cell_size = sampler.ground_cell_size if sampler is not None else float(config["ground"]["flat_cell_size"])
    return osm_ground.ground_grid(world, sampler, lambda x, z: _xz_to_latlon(x, z, origin_lat, origin_lon),
                                  cell_size, box, config["ground"].get("reviewed_dropouts", []))


def _write_ground_only(args) -> None:
    """Adds or replaces the ground grid of an existing course world, over the
    box the map's paper shows (osm_ground.world_box) round its placed holes."""
    course_folder = Path(args.out) / args.ground_only
    with open(course_folder / "course.json", "r", encoding="utf-8") as f:
        course = json.load(f)
    world_path = course_folder / course["world"]
    with open(world_path, "r", encoding="utf-8") as f:
        world = json.load(f)
    hole_jsons = []
    for hole_ref in course["holes"]:
        with open(course_folder / hole_ref, "r", encoding="utf-8") as f:
            hole_jsons.append(json.load(f))

    config = load_generation_config(args.config, args.ground_only)
    projection = world["projection"]
    origin_lat, origin_lon = float(projection["origin_lat"]), float(projection["origin_lon"])
    elevation = _make_elevation_sampler(args, config, origin_lat, origin_lon)
    box = osm_ground.world_box(osm_ground.placed_hole_points(world, hole_jsons), float(config["ground"]["margin"]))
    world["ground"] = _course_ground(world, elevation, origin_lat, origin_lon, config, box)
    try:
        osm_publish.publish(course_folder, {course["world"]: osm_ground.course_world_text(world)})
    except OSError as e:
        print(f"→ Could not write the course world: {e}", file=sys.stderr)
        sys.exit(1)
    _report_elevation(elevation)
    ground = world["ground"]
    heights = osm_ground.heights_from_rows_cm(ground["heights_cm"])
    relief = max(heights) - min(heights)
    print(f"→ Ground: {ground['columns']}x{ground['rows']} cells of {ground['cell_size']} m, "
          f"relief {relief:.1f} m, in {world_path}", file=sys.stderr)


# Letters that do not decompose to ASCII; everything else loses its accents.
_SLUG_LETTERS = {"ø": "o", "æ": "ae", "å": "aa", "ß": "ss", "þ": "th", "ð": "d", "ł": "l", "œ": "oe"}


def slugify(name: str) -> str:
    """File-safe id: "Kalø Golf Club" -> "kalo_golf_club"."""
    lowered = "".join(_SLUG_LETTERS.get(c, c) for c in name.lower())
    ascii_only = unicodedata.normalize("NFKD", lowered).encode("ascii", "ignore").decode("ascii")
    return re.sub(r"[^a-z0-9]+", "_", ascii_only).strip("_")


def _project_root() -> Path:
    return Path(__file__).resolve().parent.parent.parent


def main():
    ap = argparse.ArgumentParser(
        prog="osm_golf_convert.py",
        description="Convert an OSM golf course to hole JSON files (golf++ schema)",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  python osm_golf_convert.py "Aarhus Golf Klub"
  python osm_golf_convert.py --name "Skandinavisk Golf Center"
  python osm_golf_convert.py --id R3456789
  python osm_golf_convert.py --lat 56.185 --lon 10.214
        """
    )
    ap.add_argument("name", nargs="?", help="Course name to search for")
    ap.add_argument("--name", dest="name", metavar="NAME", help="Course name (alternative)")
    ap.add_argument("--id",   metavar="ID",  help="OSM relation/way ID, e.g. R3456789")
    ap.add_argument("--lat",  type=float,    help="Latitude  for nearest-course search")
    ap.add_argument("--lon",  type=float,    help="Longitude for nearest-course search")
    default_courses = _project_root() / "assets" / "world" / "courses"
    default_config = Path(__file__).resolve().parent / "osm_golf_config.json"
    ap.add_argument("-o", "--out", default=str(default_courses), metavar="DIR",
                    help="Where the course folders are: the course goes in <DIR>/<course id>/ as course.json, "
                         f"world.json and holes/hNN.json (default: {default_courses})")
    ap.add_argument("--config", default=str(default_config), metavar="FILE",
                    help=f"Generation tuning JSON (default: {default_config})")
    ap.add_argument("--overpass", metavar="URL",
                    help="Custom Overpass API URL (default: overpass-api.de)")
    default_cache = Path(__file__).resolve().parent / ".osm_cache"
    ap.add_argument("--cache-dir", default=str(default_cache), metavar="DIR",
                    help=f"Cache raw OSM/elevation responses here (default: {default_cache})")
    ap.add_argument("--no-cache", action="store_true",
                    help="Do not read or write the response cache")
    default_sheets = default_cache / "contact_sheets"
    ap.add_argument("--sheet-out", default=str(default_sheets), metavar="DIR",
                    help=f"Where the import's contact sheet SVG goes (default: {default_sheets})")
    ap.add_argument("--refresh", action="store_true",
                    help="Ignore cached responses and re-download from OSM")
    ap.add_argument("--list", dest="list_courses", action="store_true",
                    help="List matching courses with their --id values and exit")
    ap.add_argument("--no-elevation", action="store_true",
                    help="Write flat ground instead of sampling a DEM")
    ap.add_argument("--no-aerial", action="store_true",
                    help="Leave the aerial photos out: trees from OSM's woods, fairways OSM lacks from design numbers")
    ap.add_argument("--no-course", action="store_true",
                    help="Skip writing the course manifest JSON")
    ap.add_argument("--no-world", action="store_true",
                    help="Skip writing the course-world JSON")
    ap.add_argument("--ref-prefix", default="", metavar="PREFIX",
                    help="Import the course whose hole refs start with PREFIX when one boundary holds "
                         "several, e.g. P for par-3 holes P1-P9 or 'Pay & Play' for 'Pay & Play - 1' "
                         "(default: plain numbers)")
    ap.add_argument("--course-name", metavar="NAME",
                    help="Name (and id) for the imported course instead of the OSM name, "
                         "e.g. \"Kalø Par 3\" with --ref-prefix P")
    ap.add_argument("--ground-only", metavar="COURSE_ID",
                    help="Only (re)write the ground grid of an existing course world, fitted to "
                         "the course map's paper round its holes; reads the course and its holes "
                         "from the asset folders")
    args = ap.parse_args()

    if args.ground_only:
        set_cache(None if args.no_cache else args.cache_dir, refresh=args.refresh)
        _write_ground_only(args)
        return

    if not any([args.name, args.id, args.lat is not None, args.lon is not None]):
        ap.print_help()
        sys.exit(0)
    if (args.lat is None) != (args.lon is None):
        print("--lat and --lon must be provided together.", file=sys.stderr)
        sys.exit(1)

    if args.overpass:
        OVERPASS_INSTANCES.insert(0, args.overpass)

    set_cache(None if args.no_cache else args.cache_dir, refresh=args.refresh)

    # ── 1. Locate the course ─────────────────────────────────────────────────
    print("→ Locating course on OSM...", file=sys.stderr)
    course_el, course_name = _find_course(args)
    course_name = args.course_name or course_name
    course_id = slugify(course_name)
    config = load_generation_config(args.config, course_id)
    print(f"  Found: {course_name}  (id: {course_id})", file=sys.stderr)

    # ── 2. Fetch golf elements ────────────────────────────────────────────────
    print("→ Fetching golf elements...", file=sys.stderr)
    elements, tree_elements, path_elements = _fetch_elements(course_el, float(config["tree"]["outside_reach_m"]))
    fence_elements, driving_ranges = _fetch_fences(course_el, config["fence"])
    stop_places = _fetch_stop_places(course_el, float(config["bus_stop"]["reach_m"]))
    print(f"  Retrieved {len(elements)} golf elements, {len(tree_elements)} tree/wood elements, and {len(path_elements)} path elements", file=sys.stderr)

    if not elements:
        print("\nNo golf elements found inside the course boundary.\n"
              "The course may not have detailed hole mapping in OSM.\n"
              "Check coverage at: https://overpass-turbo.eu", file=sys.stderr)
        sys.exit(1)

    # ── 3. Determine coordinate origin ────────────────────────────────────────
    # Use centroid of all elements so the projection is centred over the course.
    all_latlon = []
    for el in elements:
        all_latlon.extend(_element_geom(el))
    if not all_latlon:
        print("Elements have no geometry.", file=sys.stderr)
        sys.exit(1)
    origin_lat = sum(p[0] for p in all_latlon) / len(all_latlon)
    origin_lon = sum(p[1] for p in all_latlon) / len(all_latlon)

    # ── 4. Group by hole ──────────────────────────────────────────────────────
    print("→ Grouping elements by hole...", file=sys.stderr)
    try:
        elements = select_course_by_ref_prefix(elements, args.ref_prefix or config.get("ref_prefix", ""),
                                               origin_lat, origin_lon)
        audit = osm_audit.audit_elements(elements, course_el, course_id, config,
                                         osm_checks.load_scorecard(course_id), fence_elements, driving_ranges)
        if config.get("holes"):
            elements = apply_hole_list(elements, config["holes"])
    except ValueError as e:
        print(f"\n{e}", file=sys.stderr)
        sys.exit(1)
    holes = group_holes(elements)

    if not holes:
        print("\nCould not identify individual holes.\n"
              "OSM data may be missing hole relations or ref tags.", file=sys.stderr)
        sys.exit(1)

    print(f"  Identified {len(holes)} hole(s)", file=sys.stderr)
    box = _world_box(holes, origin_lat, origin_lon, config)
    aerial = _make_aerial(args, config, holes, origin_lat, origin_lon, box)
    aerial_trees = None
    if aerial is not None:
        import osm_aerial
        aerial_trees = osm_aerial.trees(aerial, aerial.rules)
        print(f"  {len(aerial_trees)} trees stand in the aerial heights", file=sys.stderr)
    land_trees = assign_trees_to_holes(holes,
                                       tree_elements,
                                       origin_lat,
                                       origin_lon,
                                       f"{course_el.get('type')}:{course_el.get('id')}",
                                       config["tree"],
                                       aerial_trees)
    print(f"  {len(land_trees)} trees stand on the land round the holes", file=sys.stderr)
    aerial_bushes = None
    if aerial is not None:
        aerial_bushes = osm_aerial.bushes(aerial, aerial.rules)
        print(f"  {len(aerial_bushes)} bushes stand in the aerial heights", file=sys.stderr)
    assign_bushes_to_holes(holes, tree_elements, origin_lat, origin_lon,
                           f"{course_el.get('type')}:{course_el.get('id')}", config["tree"], aerial_bushes)
    assign_long_grass_to_holes(holes, [el for el in tree_elements if _is_long_grass(el)], origin_lat, origin_lon,
                               config["tree"])

    # ── 5. Build hole files (nothing is written until the import verifies) ────
    course_dir = Path(args.out) / course_id
    out_dir = course_dir / "holes"
    files: dict[str, str] = {}
    hole_paths = []

    elevation = _make_elevation_sampler(args, config, origin_lat, origin_lon)

    roughs = [pts for el in elements if el.get("tags", {}).get("golf") == "rough"
              for pts, closed in _element_shapes_xz(el, origin_lat, origin_lon) if closed and len(pts) >= 3]

    source_counts: dict[str, int] = {}
    hole_jsons: dict[int, dict] = {}
    for num in sorted(holes.keys()):
        print(f"  Processing hole {num}...", file=sys.stderr)
        h_json = hole_to_json(num, holes[num], origin_lat, origin_lon, course_id, config, elevation, roughs, aerial)
        fname = f"h{num:02d}.json"
        files[f"holes/{fname}"] = json.dumps(h_json, indent=2)
        hole_paths.append(f"holes/{fname}")
        hole_jsons[num] = h_json
        dist = math.hypot(h_json["pin"][0], h_json["pin"][2])
        path_len = _hole_json_path_length(h_json)
        width = h_json["spline"]["width"]
        source = h_json["source"]["centerline"]
        source_counts[source] = source_counts.get(source, 0) + 1
        print(f"    {fname}  par {h_json['par']}  direct {dist:.0f}m  path {path_len:.0f}m  "
              f"width {width:.1f}m  zones {len(h_json['material_zones'])}  "
              f"trees {len(h_json['trees'])}  line:{source}", file=sys.stderr)
        for warning in _scale_warnings(h_json):
            print(f"      [warn] {warning}", file=sys.stderr)

    # ── 6. Write course manifest ──────────────────────────────────────────────
    world_reference = "world.json"
    aerial_paths = None
    if aerial is not None:
        import osm_aerial
        aerial_paths = osm_aerial.paths(aerial, aerial.rules)
    world_json = course_world_to_json(course_id,
                                      course_name,
                                      course_el,
                                      holes,
                                      path_elements,
                                      origin_lat,
                                      origin_lon,
                                      hole_jsons,
                                      config,
                                      fences_to_json(fence_elements, driving_ranges, origin_lat, origin_lon,
                                                     config["fence"]),
                                      aerial_paths,
                                      clubhouse_xz(elements, origin_lat, origin_lon),
                                      stop_places,
                                      # In course coordinates: placed by no hole.
                                      [_tree_json(pt, 0.0, 0.0, config["tree"],
                                                  aerial.rules["trees"] if aerial is not None else None)
                                       for pt in sorted(land_trees, key=lambda p: (p[0], p[1]))])
    print(f"→ Cart paths (metres by source): {osm_cart_paths.lengths_by_source(world_json['cart_roads'])}",
          file=sys.stderr)
    if not args.no_world:
        world_json["ground"] = _course_ground(world_json, elevation, origin_lat, origin_lon, config, box)
    world_text = osm_ground.course_world_text(world_json)
    if not args.no_world:
        files[world_reference] = world_text

    if not args.no_course:
        course_json = {
            "id": course_id,
            "name": course_name,
            # Drawn by tooling/art/make_art.py, whose sky meets the haze at
            # the horizon. A mild summer haze; tune it per course by hand.
            "backdrop": {
                "sky": "sky.bmp",
                "land": "land.bmp",
                "haze_color": [0.75, 0.80, 0.83],
                "haze_amount": 1.0,
                "haze_distance": 800,
            },
            "sky": dict(config["sky"]),
            "green_stimp_feet": config["green_stimp_feet"],
            "rules": {"scored": True, "drops": False, "shot_xp": True, "stations": False, "balls_out": 1},
            "air": _course_air(elevation, origin_lat, origin_lon, config),
            "holes": hole_paths
        }
        if not args.no_world:
            course_json["world"] = world_reference
        files["course.json"] = json.dumps(course_json, indent=2)

    if source_counts:
        summary = ", ".join(f"{count}x {name}" for name, count in sorted(source_counts.items()))
        print(f"\n→ Centreline sources: {summary}", file=sys.stderr)
    _report_elevation(elevation)

    # ── 7. Verify what would be written ───────────────────────────────────────
    # The contact sheet and OSM to-do are diagnostics, written either way.
    findings = verify_osm_import.verify_course(
        course_id, course_name,
        [json.loads(files[f"holes/h{num:02d}.json"]) for num in sorted(hole_jsons)], json.loads(world_text),
        config.get("checks", {}), Path(args.sheet_out) / f"{course_id}.svg", quiet=True, audit=audit)
    verify_osm_import.write_osm_todo(course_name, course_el, audit,
                                     Path(args.sheet_out) / f"{course_id}_osm_todo.md")
    if findings.count("error"):
        print(f"→ The import has errors, so nothing was written to {course_dir}: fix the importer "
              "or the course's config, not the generated files.", file=sys.stderr)
        sys.exit(1)

    # ── 8. Publish ────────────────────────────────────────────────────────────
    try:
        osm_publish.publish(course_dir, files)
    except OSError as e:
        print(f"→ Could not write the course: {e}", file=sys.stderr)
        sys.exit(1)
    for rel in files:
        print(f"→ Wrote {course_dir / rel}", file=sys.stderr)
    if not args.no_course:
        print("→ Run tooling/art/make_art.py to draw its backdrop.", file=sys.stderr)
    print(f"→ Done! {len(holes)} hole(s) in {out_dir}/", file=sys.stderr)


if __name__ == "__main__":
    try:
        main()
    except OverpassUnavailable as e:
        print(f"\n{e}", file=sys.stderr)
        sys.exit(2)
    except KeyboardInterrupt:
        print("\nInterrupted. Whatever downloaded is cached, so a re-run resumes.",
              file=sys.stderr)
        sys.exit(130)
    finally:
        _trim_cache()
