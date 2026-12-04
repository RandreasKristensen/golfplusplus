# golf++ — tooling

Design and import courses for golf++, plus the Windows build helper and the
local multiplayer server.

| Path | What |
|---|---|
| `hole_editor/hole-editor.html` | Browser-based editor for holes and course worlds |
| `osm_import/` | Converts real courses from OpenStreetMap into hole/course/world JSON |
| `art/make_art.py` | Draws the rough's grass texture and every course's sky and land backdrop panoramas |
| `practice_ground/make_practice_ground.py` | Writes the made-up practice ground: a driving range and a putting and chipping green |
| `audio/make_thunder.py` | Draws the thunder heard after lightning, close and far, from seeded noise |
| `audio/make_book_page.py` | Draws the book's page turning, a short paper flick, from seeded noise |
| `audio/make_placeholders.py` | A short silence for each placeholder sound in the manifest that has none yet |
| `clean.ps1` | Frees disk space: removes build output, cargo's target folder, Python caches, `%TEMP%\golfpp-*` and MSYS2's package cache; `-DryRun` lists, `-ImportCache` also clears the importer's download cache |
| `gb.cmd` / `gb.ps1` | Windows release build helper, and local multiplayer testing (see below) |
| `release/build_release.ps1` | What Windows players download: the installer and the zip; the server package (see below) |
| `release/build_release.sh` | What macOS and Linux players download: the .dmg and the .tar.gz (see below) |
| `release/build_deps.sh` | Builds the release's SDL3, SDL3_mixer and GLM from pinned sources, on every platform |
| `net/dev.ps1` | The local SpacetimeDB server on demand: start, publish, anonymous logins, stop |
| `net/check_determinism.ps1` | Golden shots, drives and walks natively and in the server's WASM |
| `shot_lab/` | Hits the bag through the game's simulation and prints carry, apex, landing and curve (its README) |
| `picture_check/` | Rendered checks through the game's renderer: no rough on bare ground, ponds no brighter than the sky they mirror (its README) |
| `net/online_check/` | A headless client that checks a running server's answers (its README) |

## art/make_art.py

Draws `assets/world/ground/rough_grass.bmp`, `assets/world/props/fence_net.bmp`
and the two backdrop panoramas each course names, into its folder in
`assets/world/courses/`, from code and fixed seeds:

```json
"backdrop": {
  "sky": "sky.bmp",
  "land": "land.bmp",
  "haze_color": [0.75, 0.80, 0.83],
  "haze_amount": 1.0,
  "haze_distance": 800
}
```

The sky fades to `haze_color` at the horizon. The land (far ground, hills and
two or three treelines, 32-bit with alpha) is drawn in its own colours, its
alpha saying how much of it shows through the haze: the further back, the
hazier. The game draws the sky, then the land fading into `haze_color`
(`haze_amount` scales the haze, 1 as drawn), and fades its own ground and
trees into the same haze over `haze_distance` metres, so the drawn ground
melts into the backdrop. Change `haze_color` and rerun the script, as the sky
is drawn to meet it. Courses without a hand-tuned theme in the script (fresh
imports) get a default parkland one. Run it after importing a course;
`--check` fails if `assets/` is out of date.

```
python tooling/art/make_art.py
```

## practice_ground/make_practice_ground.py

Writes the hole-free hub in `assets/world/hub/` from code, the same every run:
the road and bus stop, putting green, chipping green, one range with a hill tee,
paths, named pads, tee mats, targets, arrival, book and bus anchors. This is an
authored place, not an OSM import or scored course. Change its layout in the
generator, then regenerate; never edit the output. `--check` checks layout invariants and generated files
without rewriting them. The book and bus models have their own generator,
`practice_ground/make_hub_props.py` (`--check` verifies their shipped JSON).

```
python tooling/practice_ground/make_practice_ground.py
```

## audio/make_thunder.py
Writes `assets/sound/effects/thunder_close.wav` and `thunder_far.wav` from
seeded noise (no recorded audio, nothing to license), the same every run.

```
py -3 tooling/audio/make_thunder.py
```

## audio/make_placeholders.py
Writes a tenth of a second of silence for every placeholder `.wav` in
`assets/sound/sounds.json` (its description starts "Placeholder") that has no
samples yet: the game does not load a sound with none. A new sound's
placeholder is its manifest entry, then this script.

```
py -3 tooling/audio/make_placeholders.py
```

## gb (build helper)

Run from the repo root:

```pwrshl
.\tooling\gb      # configure + build release
.\tooling\gb -r   # local server up (net/dev.ps1), build, launch golf++ on it (offline if the server fails)
.\tooling\gb -rr  # the same, stopping the running golf++ from this build first
.\tooling\gb -m   # local server up (net/dev.ps1), build, launch two anonymous clients on it
.\tooling\gb -mm  # the same, stopping the running golf++ from this build first
.\tooling\gb -x   # stop golf++ from this build and the local server
```

### Local multiplayer

`gb -m` is all it takes: `net/dev.ps1` starts `spacetime start` hidden in the
background when nothing listens on port 3000, builds the server module
(a few seconds when nothing changed), publishes it as `golfpp` when the
database is missing or the module changed since the last publish (then
regenerates the client bindings, before the game builds), and turns on
anonymous logins. Then two clients start, each its own guest account (deleted
when it closes, so its name is free again next time), on
`http://localhost:3000`, database `golfpp`. Once both close, `gb` stops the
server if it started it (`gb -r` runs its one game in its own window and
does the same); `gb -x` stops them and the server.

The server only runs while you test: the database lives in SpacetimeDB's data
directory, so it, its accounts and its settings survive `gb -x`, and the next
`gb -m` starts in a few seconds. Republishing tries an in-place migration;
when the module change refuses one, the local database is disposable (owner
decision) and is replaced with `--delete-data`, losing local accounts, bookings
and scores.

`net/dev.ps1` on its own: no arguments brings the server up, `-Down` stops it.
It needs the spacetime CLI and the Emscripten SDK (`-Emsdk`, else `EMSDK`,
else `~\emsdk`). Anonymous logins and god commands (`allow_god`, for the god menu) are turned on with `admin_set_config` as the
publisher, keeping the issuer and client id from `assets/play/online.json` (so
browser sign-in works locally too) and the database's link secret (a random
one for a new database).

---

## release (what players download)

```pwrshl
.\tooling\release\build_release.ps1
```

builds `build\dist\golfpp-setup-<version>.exe`, `build\dist\golfpp-<version>.zip`
and `build\dist\golfpp-server-<version>.zip`, the version being
`project(VERSION)` in `CMakeLists.txt`. It runs the tests,
builds SDL3, SDL3_mixer and GLM into `build\deps` (`build_deps.sh` in MSYS2's
MINGW64 shell, from the same pinned sources as macOS and Linux, in a short
work folder under `%TEMP%` because SDL3's build fails under long paths;
skipped while `build\deps` was built by the same script), builds the game
without a console window in `build\installer` against them (a fresh configure
with `build\deps` first in the prefix path, ahead of MSYS2's SDL3), stages it
with `cmake --install` (`golf++.exe`, `assets\` and the MinGW runtime DLLs it
loads, found next to the compiler: libgcc, libstdc++ and winpthreads), writes
`THIRD_PARTY.txt` next to it (`third_party.py`: the data credits and library
list in `third_party_header.txt`, then every licence, `build\deps`'s for SDL3,
SDL3_mixer and GLM, MSYS2's for the GCC runtime DLLs, and each linked Rust
crate's from `cargo metadata`) and compiles `golfpp.iss` with Inno Setup 6.
SDL3 and SDL3_mixer are static (no SDL DLLs ship); SDL3 is built without
iconv, so no libiconv (LGPL) ships, and SDL3_mixer decodes MP3, OGG and WAV
itself. Tests and development builds still use MSYS2's `mingw-w64-x86_64-sdl3`
and `-sdl3-mixer`. Then it builds
the server module (`spacetime build`, in a shell of its own so the Emscripten
environment stays out of the game's build) and zips the server package:
`golfpp.wasm`, `server/hosting.md` as its `README.md`, `LICENSE.txt` and
`THIRD_PARTY.txt`, for owners who run their own server. It needs what the
game's build needs, Python 3, Inno Setup 6
([jrsoftware.org](https://jrsoftware.org/isdl.php)), the spacetime CLI and the
Emscripten SDK (`-Emsdk`, else `EMSDK`, else `~\emsdk`).

The installer installs for the current user only
(`%LOCALAPPDATA%\Programs\golf++`, no administrator rights), with a Start menu
shortcut, an optional desktop shortcut and an uninstaller. A newer version
installs over an older one; uninstalling leaves the offline save, the
settings (`%APPDATA%\golfplusplus`) and the stored login alone. Neither the
installer nor the game is signed, so Windows SmartScreen says "Windows protected your PC": "More info",
then "Run anyway". There is no updater: players run the next installer.

### macOS and Linux

`.github/workflows/release.yml` builds them on GitHub's runners (macOS 14 and
Ubuntu 22.04), by hand from the Actions tab or on pushing a tag `alpha-v*`,
which attaches them to that tag's GitHub release (a draft when there is
none). Each runs

```bash
tooling/release/build_deps.sh build/deps        # SDL3, SDL3_mixer, GLM from pinned sources
tooling/release/build_release.sh build/deps
```

`build_deps.sh` builds SDL3 (without iconv, on every platform) and SDL3_mixer
(MP3, OGG and WAV only) as static libraries, so players need neither installed,
and the GLM headers, each with its licence in `build/deps/share/licenses`; on macOS, set
`CMAKE_OSX_ARCHITECTURES="arm64;x86_64"` and `CMAKE_OSX_DEPLOYMENT_TARGET=11.0`
first. `build_release.sh` runs the tests, builds the release in
`build/installer`, stages it with `cmake --install` and writes
`THIRD_PARTY.txt` like the Windows build, then packs:

- macOS: `build/dist/golfpp-<version>-macos.dmg`, `golf++.app` (Apple Silicon
  and Intel, macOS 11 or newer, `assets/` in its `Contents/Resources`) next
  to an Applications link to drag it onto. The app is signed ad hoc, not
  notarized, so the first launch says Apple cannot check it: the player
  opens System Settings, Privacy & Security, "Open Anyway". The save and
  settings are in `~/Library/Application Support/golfplusplus/golf++`, the
  login in the Keychain.
- Linux: `build/dist/golfpp-<version>-linux-x86_64.tar.gz`, a folder with
  `golf++`, `assets/` and `THIRD_PARTY.txt`: unpack anywhere and run
  `./golf++`. It needs glibc 2.35 or newer (Ubuntu 22.04, Fedora 36, Debian
  12), OpenGL 3.3, OpenSSL 3 and D-Bus, which every desktop has. The save
  and settings are in `~/.local/share/golfplusplus/golf++`, the login in
  the Secret Service (GNOME Keyring, KWallet); without one, sign-in asks
  for the browser every time.

A release: bump the version, publish the module to Maincloud
(`server/README.md`, Maincloud), push the commit and its tag `alpha-v<version>`
(the workflow attaches the macOS and Linux packages to a draft release),
build the installer and the server package from the same commit and attach
them, then publish the release. Before handing it out, install it on a PC
without MSYS2, Rust or the SpacetimeDB CLI (a missing DLL only shows there),
sign in and play a hole online, and check it plays offline with no network;
on a Mac and a Linux PC, check it starts, plays a hole and signs in.

---

## hole_editor/hole-editor.html

A single-file, no-install web tool for authoring hole JSON by hand. Open it
directly in any browser — no server required.

```
open hole_editor/hole-editor.html
```

In Chromium/Edge, use **open project** and choose the golf++ repo root. The
editor will read `assets/world/courses/*/course.json`, show the holes referenced by the
selected course manifest, and save the current hole back to its file in the
course's `holes/` folder. Browsers without the File System Access API can still use the
paste import/export workflow.

Run `node tooling/hole_editor/test_serialization.cjs` from the repo root to
check that an unrelated touch-up preserves material-zone gameplay and source
metadata. It uses the Node runtime also used by the determinism runner.

### Canvas controls

| Action | Result |
|---|---|
| Scroll | Zoom in / out |
| Drag background | Pan |
| Left-click element | Select |
| Drag selected element | Move |
| Right-click element | Delete |

### Toolbar modes

**select** — default mode. Click any element on the canvas to select it and
edit its properties in the right panel.

**+ point** — click anywhere on the canvas to append a new Catmull-Rom spline
control point. Points are added in order; the live spline and measurement
labels update as you place them. Switch back to select when done.

**measure** — click a point A, then point B to get the distance between them.
Right-click clears the measurement. Useful for checking zone sizes or fairway
lengths against real distances before committing.

**+ green / + bunker / + water / + fairway** — click to place a round
material zone there (16 points; greens 6 m across the radius, bunkers 3.5 m,
water 8 m, fairways 15 m). Select a zone to drag it whole; drag one of its
filled points to move it, drag a ring at a side's middle to add a point
there, and right-click a point to remove it (a zone keeps three). The panel
moves it by its centre. A zone is saved as its outline,
`{"type": "green", "outline": [[x, z], ...]}`, in the hole's frame.

**+ tree** — click to place a tree with default proportions (trunk 0.35 r ×
2.4 h, leaves 1.6 r × 3.2 h). Tree mode stays active so repeated clicks paint
trees quickly. Select a tree to adjust position and all four dimensions, or use
that tree's dimensions as the default for newly painted trees.

**fit** — resets the viewport to frame the whole hole.

**new** — clears the canvas and starts a blank hole with a short default
spline.

### Right panel

**Hole info** — set the hole `id`, `name`, `par` (1–6), fairway
`width`, and `rough_width`. Width and rough width are in metres and render live
on the canvas.

**Control points** — lists every spline point with its X/Y/Z coordinates.
Select a point on the canvas or in the list to edit X/Y/Z numerically. On a
course with land (every imported one) Y lifts the land under the hole by that
much: an imported hole is 0 everywhere, so the land is the hole as it is, and
a touch-up raises or lowers it. Selecting the tee or pin also exposes X/Y/Z
fields for quick cleanup.

**Material zones** — lists every green, bunker, water and fairway zone with
its area, point count and centre.

**Trees** — lists all placed trees. Select one to fine-tune trunk and leaf
dimensions.

**Export / Import** — Export copies the current hole as a JSON string to the
clipboard (and displays it in the textarea). Import accepts a pasted JSON
string and loads it into the editor. Use this to load an OSM-converted hole,
tweak it, then export the final version.

### Status bar

The top-right overlay always shows:

```
{scale}px/m  |  hole: {direct}m direct / {path}m path  |  pts:{N}  |  zones:{N}  |  trees:{N}  |  x:{N} z:{N}
```

The cursor X/Z coordinates update live as you hover — handy for placing zones
at exact positions relative to the tee (which is always at 0, 0).

### Coordinate system

The tee sits at `[0, 0, 0]`. X runs east, Z runs forward (roughly toward the
pin), Y is elevation. All distances are in metres.

---

## osm_import/osm_golf_convert.py

Run the commands below from `tooling/osm_import/`.

Queries OpenStreetMap via the Overpass API and converts a real golf course into
hole JSON files and a course manifest, ready to load directly into the game or
open in the editor.

### Requirements

```bash
pip install requests  # optional; falls back to Python's standard library
```

### Usage

```bash
# Search by course name — resolved through Nominatim, so this is fast now
py -3 osm_golf_convert.py "Marienlyst Golfklub"

# See every course the name matches, with the --id to use for each
py -3 osm_golf_convert.py "St Andrews" --list

# Nearest course to a lat/lon — useful when you're standing on the course
py -3 osm_golf_convert.py --lat 56.180454 --lon 10.156731

# By OSM ID — most reliable when several courses share a name or a site
py -3 osm_golf_convert.py --id W1019045811
py -3 osm_golf_convert.py --id R3456789

# Custom output directory: the course goes in <dir>/<course id>/
py -3 osm_golf_convert.py "Aarhus Golf Klub" -o some/other/courses

# Skip writing the course manifest
py -3 osm_golf_convert.py "Aarhus Golf Klub" --no-course

# Use generator tuning, including tree dimensions and hub path filtering
py -3 osm_golf_convert.py "Marienlyst Golfklub" --config osm_golf_config.json

# Flat ground, no elevation
py -3 osm_golf_convert.py "Aarhus Golf Klub" --no-elevation

# One boundary holding two courses told apart by ref (Kalø: 1-18 and P1-P9);
# the course's config entry can set "ref_prefix" instead
py -3 osm_golf_convert.py --id W96706717 --ref-prefix P --course-name "Kalø Par 3"
# A worded prefix compares by its letters ("Pilebanen 3", "Pay & Play - 3")
py -3 osm_golf_convert.py --id W44039647 --ref-prefix Pilebanen --course-name "Odense Pilebanen"

# Re-download instead of reusing the cached OSM responses
py -3 osm_golf_convert.py --id W1019045811 --refresh
```

Use `--id` for anything you intend to keep. Names are ambiguous — "St Andrews"
alone matches seven courses on the same site — and `--list` exists to turn a
name into the right id once, so later re-imports are reproducible.

### Elevation

OSM carries no usable height data for golf features, so the converter samples a
digital elevation model into the course world's `ground` grid. The game takes
every height from that land, holes included: an imported hole is flat (every
`y` is 0) and only lifts the land by its own heights, which the hole editor
can touch up. This is the same idea as the LiDAR import in TGC Designer Tools.

**In Denmark** the DEM is the Danish Elevation Model (Danmarks Højdemodel,
DHM/Terræn, on [Dataforsyningen](https://dataforsyningen.dk); `osm_dhm.py`):
national lidar, a 0.4 m bare-earth grid with trees and buildings removed. It
shows green contours, bunker hollows, mounds and swales. It comes from Dataforsyningen's WCS, which needs a free token: put it
in `osm_import/dataforsyning_token.txt` (gitignored, never commit it) or the
`DATAFORSYNINGEN_TOKEN` environment variable. The converter fetches 1 km
squares at `elevation.dhm.pixel_size` metres (1), 4 MB and a few seconds each,
into `.osm_cache/dhm/`; an 18-hole course is 6-9 squares. The ground grid is
`elevation.dhm.ground_cell_size` metres (2), about 2 MB of course world.

**Elsewhere** it is the [Terrarium elevation tiles](https://registry.opendata.aws/terrain-tiles/)
from AWS Open Data (`osm_elevation.py`): PNG map tiles whose pixels encode
height, built from SRTM (~30 m) worldwide, USGS NED (10 m or better) in the
USA and national lidar in some European countries. They are free, need no
account and have no rate limit. A course needs a handful of tiles at zoom 14
(`elevation.terrarium.zoom`), about 65 KB each, in `.osm_cache/terrarium/`.
That gives the landform (the uphill second shot, the valley to carry, a plateau
green) but not green contours, bunker lips or mounding, so its ground grid is
coarse: `elevation.terrarium.ground_cell_size` metres (20).

Both are downloaded once: every later import, moved hole or new ground grid in
the same area reads the cache with no network at all. Both require
attribution: see `docs/todo/launch_todo.md`.

The `ground` grid covers the course world's box (`osm_ground.world_box`): the
game's course map round the holes, turned and shaped as its paper shows it,
plus `ground.margin`, so the map is land to its edges and a hole at the
course's edge looks out over more of it. The aerial reading covers the same
box. Its heights are
relative to hole 1's start: each hole's tee height above sea level goes in
`source.tee_elevation`, and the course world puts each hole start at that
height relative to hole 1. It is stored as `heights_cm`, one line per grid row
in whole centimetres (a row's first height, then the step to each next one),
which keeps a 2 m grid small. To add or refresh it on a course world that
already exists, including a hand-made one (it needs `projection`):

```bash
py -3 osm_golf_convert.py --ground-only marienlyst_golfklub
```

With `--no-elevation` the ground is written flat, every `ground.flat_cell_size`
metres.

### Caching and rate limits

Overpass and Nominatim are donated infrastructure. The converter tries to be a
good citizen:

- every response is cached under `tooling/osm_import/.osm_cache/`, so a re-run after a
  config tweak costs zero requests (`--refresh` forces a re-download,
  `--no-cache` disables it)
- it checks the Overpass slot endpoint and waits when the server is busy
- at least two seconds between Overpass calls, and 429/504 back off
  exponentially rather than retrying immediately
- queries are scoped to the course *area* rather than its bounding box, which
  is both cheaper for the server and more accurate — a bbox around the Old
  Course also contains the town of St Andrews and six other courses
- a hard ceiling on requests per run, so a bug cannot turn into a loop
- the cache is capped by `cache.max_gb` in `osm_golf_config.json` (5): after each run
  `osm_cache.py` deletes the least recently used downloads (by modification time; a reuse
  touches the file) above the cap, never the ones that run used or `contact_sheets/`

A full 18-hole import is normally under ten requests.

### Generator config

`osm_golf_config.json` controls values that should survive regeneration:

```json
{
  "tree": {
    "trunk_radius": 0.65,
    "trunk_height": 5.0,
    "leaf_radius": 4.7,
    "leaf_height": 6.0,
    "max_per_hole": 200,
    "outside_reach_m": 80.0,
    "max_distance_from_line_m": 95.0,
    "wood_m2_per_tree": 150.0
  },
  "hole": {
    "fallback_width": 20.0,
    "fallback_rough_width": 32.0,
    "rough_width_multiplier": 1.55
  },
  "world": {
    "max_shortcut_length": 180.0,
    "max_path_distance_from_holes": 75.0,
    "fairway_avoidance_clearance": 8.0,
    "fallback_road_extra_offset": 8.0,
    "max_shortcut_count": 12
  },
  "courses": {
    "marienlyst_golfklub": {
      "tree": {
        "trunk_height": 5.0,
        "leaf_radius": 4.7
      }
    }
  }
}
```

Trees come from `natural=tree` nodes, `natural=tree_row` lines, and woods and
scrub planted at one tree per `wood_m2_per_tree` (an even jittered grid), both
inside the course and up to `outside_reach_m` beyond its boundary, where a
hole's edge often is. Each tree goes to the hole whose line it is nearest, up
to `max_distance_from_line_m` away, keeping the `max_per_hole` nearest the line;
none stand on the fairway's middle or on greens, bunkers and water.

The top-level values are defaults. Entries under `courses` are keyed by the
generated course id and override only the fields listed there. The file also
holds `elevation`, `ground`, `zones` (outlines, see below),
`generated_fairway` and `checks` (verification tolerances, see below).

The HTML hole editor also loads this file when you open the project root. Use
its generator config panel for tree defaults and path filtering values, then
save config before running the OSM converter again. When a course is selected,
the editor writes the active course override as well as the default value so
regenerating Marienlyst does not silently keep stale course-specific settings.

### Course-world editing

`hole-editor.html` has a world view for course world data. Open the project root,
select a course with a `world` manifest entry, then switch to world view to:

- move and rotate complete holes (drag a hole's outline; Q/E or the panel turns it)
- draw fences: **+ fence** adds a pole where you click, to the end of the
  selected fence or as the first pole of a new one; drag poles to move them,
  right-click one to delete it, and set the fence's height in the panel. A
  fence needs two poles to be saved.

Cart paths, walking shortcuts, collectibles and interactables come from the
importer and are not edited in world view. Walking shortcuts, spawn zones and
interactables are not read by the game yet; they are placeholders for
NPC/interaction work.

Use area select in hole view to drag a selection rectangle around editable
points; the editor highlights everything inside the box and can bulk-delete
selected trees, zones and control points.

Save hole, save world, and save config are separate on purpose. Hole JSON uses
per-hole local coordinates, while world JSON uses shared course coordinates.

### Fences

A course world's `fences` are `{"poles": [[x, 0, z], ...], "height": h}` in
course coordinates: a pole at each point and a net between each pair, from the
ground (poles stand on it; their y is ignored) up to `height` metres. Shots hit
both: poles like tree trunks, nets catching the ball with little bounce
(`fence` in the game's tuning). The importer makes one from every
`barrier=fence` way within `fence.outside_reach_m` of the course: a pole at each
node, and more where two are over `fence.max_pole_spacing_m` apart. Its height
is the way's `height` tag, else `fence.driving_range_height_m` along a
`golf=driving_range` (the tall ball-stop net), else `fence.default_height_m`;
an untagged fence is a `FENCE_NO_HEIGHT` note in the audit.

### Output

The converter writes each course into a folder of its own in the game's
assets by default:

```
../../assets/world/courses/aarhus_golf_klub/
  course.json      ← course manifest
  world.json       ← course world
  holes/
    h01.json
    h02.json
    ...
```

The import is built and verified in memory first; with any verifier error it
returns nonzero, writes only the contact sheet and OSM to-do (under
`--sheet-out`) and leaves the course folder untouched. A verified import is
staged beside its targets and replaced file by file (`osm_publish.py`); a failed
replacement restores the previous files. The converter replaces only the files
it generates (`course.json`, `world.json`, the holes it lists, honouring
`--no-course`/`--no-world`) and never deletes anything, so hand-made art and
other holes stay. A process killed mid-publication leaves `.import_incomplete`
in the folder and `verify_osm_import.py` reports that course as an error until
an import completes.

(`tooling/art/make_art.py` then adds `sky.bmp` and `land.bmp`.) The course
manifest's references are relative to its folder:

```json
{
  "id": "aarhus_golf_klub",
  "name": "Aarhus Golf Klub",
  "holes": [
    "holes/h01.json",
    ...
  ],
  "world": "world.json"
}
```

### What the converter does

1. Locates the course on OSM and reads its boundary.
2. Fetches every `golf=*` element inside it (fairways, greens, bunkers, water
   hazards, tees, pins, hole ways) and every pond (`natural=water`, played as
   a water hazard), leaving out those of a neighbouring course's boundary
   (see below).
3. Audits them for missing information (below) and writes what to map in OSM.
4. Groups elements by hole using, in order: **hole relations** (if the course
   is fully mapped), **`ref` tags** on individual elements, the course's
   **`holes` list** in the config, or **spatial proximity** as a fallback.
5. For each hole:
   - Reprojects WGS84 coordinates to local metres with the tee at `[0, 0, 0]`.
   - Takes the line of play from the `golf=hole` way, else the fairway
     polygon's centreline, else a straight line.
   - Estimates fairway width from the polygon's cross-section.
   - Takes every green, bunker, water and fairway polygon as its outline,
     and makes a fairway where OSM has none (below).
   - Estimates par from the length if OSM has no `par` tag.
6. Writes the course world, each hole start exactly on its hole's tee.
7. Verifies the result and draws its contact sheet (below).

### Zones are outlines

A material zone is `{"type": "bunker", "outline": [[x, z], ...]}`: the OSM
polygon in the hole's frame (`osm_outline.py`), simplified so no dropped point
is more than `zones.simplify_meters` (0.5 m) off it, and grown about its middle
to `zones.min_area` when OSM's is smaller. A stream mapped as a line becomes
overlapping strips `zones.stream_half_width` either side of it. Bunkers closer
than `zones.bunker_join_gap` (1.5 m, a mapping seam rather than a grass
island) are joined into one outline by closing them on a grid of
`zones.bunker_join_cell`; bunkers further apart stay apart, as pot and
cluster bunkers are. The game carves overlapping bunkers to one floor in any
case.

A hole whose pin has no green in OSM gets a circle at the pin
(`source.made_green`, a `GREEN_MADE` warning). A hole with no fairway polygon
takes its fairway from the aerial photos where an area's source covers the
course (below), else one from `generated_fairway`'s design numbers, which name their sources:
it runs from the tee to the pin, 40 yd wide for a par 4 and 35 yd for a par 5,
narrowing from 200 yd out to 25 yd at the green, and a par 3 is 25 yd wide all
the way. The course's mapped rough (`golf=rough`) is cut out of it, which can
leave it in pieces; a piece off the hole's line is dropped (`source.fairway`
`"generated"`, a `FAIRWAY_GENERATED` note: map the fairway in OSM). The game
paints fairway only inside a hole's fairway zones then, rough everywhere else
on its ribbon.

### Cart paths

Every course gets one cart path network (`osm_cart_paths.py`, the
`cart_paths` config), the course world's `cart_roads`: routed on a grid
from the clubhouse (OSM's `golf=clubhouse`, where mapped) to the first tee,
down each hole from its tee to its green on the side away from the other
holes, and from each green to the next tee, so every green connects to the
next tee (`CART_PATH_GAP` is an error otherwise). It follows OSM's cart
paths, service roads, tracks and footpaths where mapped, then paths read
from the aerial photos where OSM has none, else it is made through the
rough. It keeps the distances course architects give (Brauer, Golf Course
Industry's "Design Conceptions"): 8 ft wide, 40-60 ft off the fairway and
the green, 25-40 ft off the tee, clear of bunkers and water but for a
bridge, and crosses a fairway only where it must. Corners are smoothed into
curves a cart takes at speed; a hook tighter than that becomes two stretches
that meet. Each stretch records its `source` (`osm` with its `osm_ref`,
`aerial` or `generated`). The game lays them on the ground as walkable
slabs and draws them draped on it (`src/game/cart_path.h`).

### Ground cover from aerial photos

Where an area's aerial source covers the course, the importer reads what
OSM leaves out from photos and heights (`osm_aerial.py`, the `aerial`
config): a hole's fairway when OSM maps none (`source.fairway` `"aerial"`),
bunkers and ponds clear of OSM's (`source.aerial_bunkers`,
`source.aerial_waters`), paths where OSM maps none (cart paths, above), and every tree, each at its measured height and
crown in place of trees planted through OSM's woods: those no hole takes
(further than `max_distance_from_line_m` from every line, or past a hole's
`max_per_hole`) are the land's, the course world's `trees`, one per line.
OSM's layout (hole
lines, tees, greens) always comes first; mapping a fairway in OSM still beats
the photo's.

The reading calibrates itself on each course. The hole lines run down the
fairways, so the photo along them (short of tees and greens) is the course's
mown grass: its colour and near infrared make a signature, fitted to the
lines' most alike pixels so carries over rough drop out. A hole's fairway is
the ground within `mown.corridor_meters` of its line that matches it, closed,
its small holes filled, in pieces that come within `mown.line_reach_meters`
of the line (mapped lines run straight from tee to green, cutting a dogleg's
corner through trees). When too little of a line is near that grass
(`mown.least_line_share`) the photo is no use there and the design numbers
make the fairway. Sand is ground brighter than nearly all the rough near the
hole lines (`sand.rough_percentile`) and much less green than the grass,
compact (not a path) and cut into it: a course whose rough is as pale as its
sand loses bunkers rather than gaining false ones. Water is ground far darker
in the infrared than the grass and not green (a shadow on grass is dark but
green), each pond found whole over the course; a tree stands at each top of
the surface above the terrain, with flat roofs left out.

| Area | Source | Data |
|---|---|---|
| Denmark | `aerial_dk.py` | GeoDanmark's spring orthophoto, colour and colour infrared (`orto_foraar`, flown before the rough greens up), and the Danish Elevation Model's terrain and surface; the Dataforsyningen token. |

A new area is a source module with the same interface (`NAME`,
`DESCRIPTION`, `in_coverage`, `available`, `layers` returning
`osm_aerial.Layers`) in `AERIAL_SOURCES` of `osm_golf_convert.py`, and its
own numbers, where it needs them, under `aerial.sources.<NAME>` in the
config. Its photos need a near-infrared band and its heights a surface model,
and their licence must allow derived data in the game, credited. Every
square is cached in `.osm_cache/aerial_<area>/`. `--no-aerial` imports
without it. The reading needs `numpy` and `scipy` (and Denmark's source
`Pillow`): `py -3 -m pip install numpy scipy pillow`.

A green under half of a real one (`checks.green_reference_m2`, 525 m², the
USGA's average) is a `GREEN_SMALL` note: OSM's outline is worth checking
against the orthophoto. The shipped 18-hole courses' median greens are
360–500 m²; Marienlyst's and Mollerup's par 3 greens are mapped as tiny
shapes and grown to the least area.

### Verifying an import

Every import ends with a verification, and `verify_osm_import.py` runs the same
checks on what is already in `assets/` (after a re-import or hand edits):

```bash
py -3 verify_osm_import.py mollerup_golf_club
py -3 verify_osm_import.py --all --quiet       # exit status 1 on any error
```

It checks the generated files — holes, course world and the course's entry in
`testdata/scorecards.json` — and audits the course's OSM data again (from the
cache, else OSM; `--no-osm` skips that), and prints a per-hole table (par,
length, direction, and the scorecard's beside them) and coded findings
(`osm_checks.py`):

```
WARN  HOLE_LENGTH: hole 4 is 322 m, the scorecard says 395 m (-19%)
ERROR HOLE_BEARING: hole 6 was expected to face west (270°) but faces north (355°)
```

An **error** means the course is wrong; a correct import has none. A
**warning** is worth a look in the editor; an **info** note is true of real
courses too. Tolerances are the `checks` section of `osm_golf_config.json`.

| Code | Level | Needs a scorecard | Meaning |
|---|---|---|---|
| `HOLE_COUNT` | error | – | Holes imported against the scorecard's, or against the world's hole starts |
| `NUMBERING_GAP` | error | – | Hole files out of order or numbers missing |
| `PAR_MISMATCH`, `TOTAL_PAR` | error | yes | Par differs from the scorecard |
| `HOLE_LENGTH` | warn / error | yes | Length along the line of play off the scorecard by `length_warn` / `length_error` |
| `HOLE_BEARING` | warn / error | yes | Tee-to-pin direction off the scorecard's by `bearing_warn_deg` / `bearing_error_deg` |
| `TEE_GREEN_PAIRING` | error | yes | A hole far off its length whose tee matches another hole's green |
| `NAME_MISMATCH` | warn | yes | Hole name differs from the scorecard's |
| `HOLE_START_MISMATCH` | error | – | The world hole start is not the hole's tee, so the game draws the hole elsewhere |
| `PROJECTION` | error | – | Tee-to-pin distance differs from the geodesic (Vincenty) one |
| `GREEN_SHARED` | error | – | Two holes finish on the same pin |
| `HOLES_OVERLAP` | error | – | One hole runs along another for most of its length: imported twice |
| `GREEN_MISSING`, `PIN_OFF_GREEN` | error | – | A hole without a green, or whose pin is off it |
| `LOADER`, `ZONE_FORMAT` | error | – | Something `hole_loader.cpp` would refuse (e.g. an old `radius` zone) |
| `ROUTING` | warn / error | – | Long walk from a green to the next tee, naming a nearer tee if there is one |
| `PAR_LENGTH`, `LINE_DETOUR` | warn | – | A length implausible for its par; a line of play far longer than tee to pin |
| `ZONE_FIT`, `GREEN_MADE`, `TEE_SHARED` | warn | – | See above; two holes starting on one spot |
| `HOLES_CROSS` | info | – | Two holes cross (the Old Course's 7th and 11th really do) |
| `TREES_SPARSE` | info | – | A side of a hole with hardly a tree (`sparse_trees_per_100m` within `tree_side_m`), named left/right with its compass direction: if it is wooded in real life, map the trees in OSM |

**Contact sheet.** Each verification also writes a north-up SVG of the course
(`osm_contact_sheet.py`) to `.osm_cache/contact_sheets/<course>.svg` (the path
is printed; `--sheet-out` changes it): every hole's line from a numbered disc
at the tee to its number at the green, the greens, bunkers and water as the
game sees them, a dashed red arrow along the scorecard's direction for each
hole, grey dashes from each green to the next tee, and the findings. Hold it
beside the club's course map: a wrongly numbered or reversed hole is obvious
in a minute.

**Reference data.** `testdata/scorecards.json` holds, per course id, the
published par and length of each hole (`metres`, along the line of play, from
the tee set named in `tees`), optionally its direction (`bearing_deg`, or
`faces`: `N`, `NE`, … `NNW`), the `sources` and a `confidence` note saying how
the numbers were taken. Every course in `assets/world/courses` has one.

Current results (`--all`): no errors. Warnings: Marienlyst's 1st and 5th are
16-19% short of the club's rounded lengths; Mollerup's 4th is 19% short of the
back tee (OSM's tee is the 53 tee's) and its 13th 20% long (OSM's hole way
starts behind the back tee), and a snaking bunker on its 4th fits its
ellipses at 62%; Kalø's 11th has no green in OSM; the Old Course's 2nd is
62 m short of the championship tee, which OSM does not map; Mollerup Par 3's
card has no lengths but the 6th's.

### Typical workflow

```bash
# 1. Convert, and read the audit and the verification
py -3 osm_golf_convert.py "Skandinavisk Golf Center"

# 2. Fill the gaps in .osm_cache/contact_sheets/<course>_osm_todo.md in OSM,
#    add the course's scorecard to testdata/scorecards.json, and re-import
#    (--refresh to fetch your edits) until the audit has no warnings and the
#    verification no errors

# 3. Only then touch up holes in the editor
open ../hole_editor/hole-editor.html
```

### Two courses on one site

A single `leisure=golf_course` polygon often covers more than one layout.
Augusta National's contains the Par 3 Course, so hole refs 1–9 appear twice —
once for a 410 m par 4 and once for a 125 m par 3.

The converter detects contested refs and keeps the layout that the
unambiguously-numbered holes belong to, judging each candidate by how close it
sits to them and how well its length matches theirs. Features that carry a
contested ref but sit far from the winning centreline — the other layout's
tees, pins, greens and bunkers — go with it. The run prints what it dropped.

Two lines with one ref that end on the same green are one hole mapped once per
tee set (Kalø's 5th and 7th), not two courses: the back tee's line is kept.

If you actually wanted the other layout, find its own polygon with `--list`
and import that by `--id`.

When another course has its own `leisure=golf_course` beside or inside the
boundary (Mollerup's "Pitch and Putt" is drawn inside Mollerup Golf Club's; St
Andrews' New Course is beside the Old), every golf feature inside a course
drawn within this one, or inside another boundary and outside this one, is
left out, and the run says how many; where two boundaries only overlap at an
edge, features stay. Import the other
course by its own `--id`, with `--course-name` for a better name than OSM's:

```bash
py -3 osm_golf_convert.py --id W143371710                                    # Mollerup Golf Club
py -3 osm_golf_convert.py --id W1010269501 --course-name "Mollerup Par 3"
```

### A course's day of the year

Every course is played on one day of the year, its own, so the courses show
the seasons between them: the trees' leaves, colours and how much a crown
slows a ball follow it (`assets/play/tuning/trees.json`). Its `courses` entry
in `osm_golf_config.json` sets its `sky` (`date` as `"MM-DD"`, and
`utc_offset_hours`: 2 in Danish summer time, else 1, and `clock_shift_hours`:
how far its clock runs ahead of the shared one, spread round the day so the
courses stand at different times of day at once) and its `air` (DMI's
1991-2020 normals for that day: mean temperature and daily range, which set
how thin the air is), so a re-import keeps them.

### Courses without hole numbers

Some courses are mapped with no `ref` on anything, so nothing says which hole
is which. The fix is in OSM: tag each `golf=hole` line `ref=<hole number>`
(the audit's `LINE_NO_REF`). Until then, give such a course its holes in play
order under `holes` in its `courses` entry of `osm_golf_config.json`, worked
out from the published scorecard (pars and lengths) and from each green being
a short walk from the next tee:

```json
"mollerup_golf_club": {
  "holes": [
    {"line": "W1010266853", "par": 3},
    {"tee": "W1010269500", "green": "W1010266856", "par": 3},
    ...
  ]
}
```

`line` is a `golf=hole` way. A hole mapped without one takes a `tee` and a
`green`: the tee is a `golf=tee` element, or the hole's fairway, whose point
furthest from the green becomes the tee (a guess, `TEE_GUESSED`: better to
map the hole's line). `par` is used where OSM has none.
Hole lines not in the list are dropped (Mollerup has a 19th line that is on no
scorecard). The direction a line is drawn in does not matter: half of
Mollerup's run green to tee, and each hole is turned to end at its pin.

Mollerup Golf Club's list was matched line by line to the club's course map
(mollerupgolfclub.dk/baneguide), and its verification checks every hole's
length and direction against the club's card and map. Mollerup Par 3 needs no
list: its six hole lines are mapped and numbered in OSM.

### Missing OSM data: the audit

Wherever OSM is silent the converter guesses — a hole with no `golf=hole` line
gets a made-up tee, a line without `par` a par from its length — and a guess
can be wrong without any check noticing (the scorecard checks can't catch a
short hole on a course whose card has no lengths). So every import first
audits the raw OSM features (`osm_audit.py`) and reports each gap as a coded
finding saying what is missing, where, and what to draw or tag:

```
WARN  LINE_OUTSIDE_COURSE: hole 6's line way/1565386487's tee end at (56.211556, 10.190986) is 28 m
      outside the course boundary way/1010269501, so what is mapped there (the tee, water, bunkers) is
      left out of the import: extend the boundary (leisure=golf_course) to take it in
WARN  LINE_NO_PAR: hole 4's line way/1565386485 has no par tag, so par 3 was guessed from its 166 m:
      tag par= from the scorecard
```

The same findings are written as a checklist to
`.osm_cache/contact_sheets/<course>_osm_todo.md`, with a link to every feature
and to the OSM editor at every spot, and the warnings are on the contact
sheet. Fix them in OSM (the map gets better for everyone) and re-import with
`--refresh`; a well-mapped course audits with no warnings. A **warn** is a
guess the import made; an **info** note is only less complete than it could
be. Distances are the `audit` section of `osm_golf_config.json`.

| Code | Level | What is missing, and what to map |
|---|---|---|
| `HOLE_LINES_MISSING` | warn | Fewer `golf=hole` lines than the scorecard's holes (the holes are listed one by one below it) |
| `HOLE_LINE_MISSING` | warn | A green no hole line ends on: draw the line tee to green, with `ref` and `par`. Names unused tees nearby and the fairway leading to it |
| `TEE_GUESSED` | warn | The course config takes a hole's tee from its fairway's far end: map the tee and the line, then drop the hole from the config |
| `GREEN_MISSING` | warn | Nothing tagged `golf=green` at a line's end: the import makes a round green |
| `LINE_OUTSIDE_COURSE` | warn | A hole line's tee or green end lies outside the course boundary, so what is mapped there is left out: extend the boundary |
| `LINE_NO_PAR`, `LINE_NO_REF` | warn | Par guessed from the length, hole numbered from where it lies (info when the config supplies it) |
| `REF_GAP` | warn | No line has some hole number |
| `SCORECARD_MISSING`, `SCORECARD_NO_LENGTHS` | warn | Nothing in `testdata/scorecards.json` to check the import against; research the club's card |
| `SCORECARD_NO_DIRECTIONS`, `LINE_NO_DIST` | info | No directions in the card; no `dist:*` tags on the lines |
| `FAIRWAY_MISSING` | info | A par 4 or 5 whose line crosses no fairway |
| `HOLE_LINE_REVERSED`, `TEE_MISSING` | info | A line drawn green to tee (reverse the way); no `golf=tee` area at a line's start |
| `GREEN_UNUSED`, `TEE_UNUSED` | info | A green or tee no hole uses: a practice green (name it so) or a hole still to map |
| `SECOND_LAYOUT`, `LINE_UNUSED`, `REF_SHARED` | info | Lines left out: another layout in the boundary, or not in the config's hole list; one ref on several lines |
| `FENCE_NO_HEIGHT` | info | A fence without a `height` tag, and the height it was given: tag `height=` |
| `PIN_MISSING`, `COURSE_NAME_MISSING` | info | Pins go in the middle of their greens; an unnamed boundary |

Check coverage before running by pasting this into
[overpass-turbo.eu](https://overpass-turbo.eu):

```
[out:json];
relation["leisure"="golf_course"]["name"~"Your Course Name",i];
(._;>>;);
out geom;
```

If you only see the outer boundary and no internal features, the course isn't
mapped at hole level yet and manual editing will be needed.

The single most valuable thing a course can have mapped is the `golf=hole`
way — the surveyed centreline from tee to green. It is what a scorecard
measures along, so it fixes both the hole's length and its shape, and the
converter prefers it over everything else. A course with hole ways imports
close to its real yardage; one without falls back to slicing fairway polygons
and will need the editor.

### What still needs the hole editor

Even a cleanly imported course is a starting point, not a finished one:

- **Green and bunker shapes.** OSM polygons become ellipses (a few for a bent
  bunker). Expect to touch these up; `ZONE_FIT` names the ones that fit worst.
- **Elevation detail outside Denmark.** A 10–30 m DEM gives the landform, not
  green contours or mounding.
- **Trees.** Positions come from `natural=tree` nodes and planted woodland, so
  they are plausible rather than exact, and are capped per hole. Trees OSM
  doesn't have are better mapped there (`TREES_SPARSE` points at bare sides).
- **Water.** Lakes and creeks become chains of ellipses; check their banks.
- **Fairway width** falls back to 20 m wherever OSM has no fairway polygon, or
  where the polygon is a shared double fairway and therefore not one hole's.
  The fairway ribbon is one width from tee to green, so a wide fairway (47-70 m
  in OSM on some courses) also reaches 25-35 m either side of the tee, where a
  real fairway starts well out from it.

What you should *not* have to redo by hand is the overall layout: hole
positions, lengths, doglegs, par, and the fall of the land.

### Finding an OSM relation ID

Go to [openstreetmap.org](https://openstreetmap.org), search for the course,
click the result, and copy the relation ID from the URL or the sidebar. Pass
it as `--id R<number>`. This is more reliable than name search for courses
with common or ambiguous names.
