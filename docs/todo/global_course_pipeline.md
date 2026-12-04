# Global course imports

Implement an automatic, reproducible worldwide course importer whose geometry is
traceable to evidence and whose failures explain what to map. Preserve the
current game's course-building and rendering behavior. Courses are delivered as
the packages defined in [courses as server data](course_tables.md); that plan
stores, uploads and serves them and does not depend on this one.

The decisions below include the owner's corrections during the research on
2026-11-27. They supersede earlier suggestions to generate missing fairways,
approximate tees, retain Danish aerial classification, or interrupt players for
ordinary course-content updates. Implement the checklists in dependency order.
No further owner design decisions are required by this plan. Measurement tasks
have acceptance rules; a failed rule is an implementation failure to resolve,
not permission to relax the requirement.

## 1. Fixed scope and owner decisions

- [ ] All acquired information must be publicly available for free under
  existing published permissions that cover the intended use. This applies
  equally to game sources, references, assistant imagery and model weights.
  Ordinary free registration/API tokens and attribution, as with Danish lidar
  and OSM, are acceptable. No paid licence, negotiated grant, sales enquiry,
  permission-dependent partnership, credit-card requirement, paid subscription,
  expiring trial or billable overage. Enforce free quotas and stop rather than
  incur a charge. Unknown/insufficient permission means unsupported coverage;
  never ask the owner to obtain a bespoke licence to complete this plan.
- [ ] Use OSM for hole routing and physical surface geometry; terrain rasters for
  ground; the published Meta/WRI canopy-height raster for vegetation evidence.
  Acquire all inputs automatically and cache them. Operate no OSM database,
  Overpass instance, GIS service, or always-running updater.
- [ ] Keep the OSM mapping assistant independent of game imports. Its purpose
  is to identify and help a mapper correct OSM, not supply private imagery-derived
  game geometry. The game/importer consumes ordinary OSM snapshots, terrain and
  canopy; it requires no assistant, imagery, ML output, account or model. Reviewed
  edits go through the mapper's OSM editor and become normal upstream OSM data.
- [ ] Require actual OSM area geometry for teeing areas, fairways, target greens,
  bunkers and water. Points, names, hole centrelines and generated corridors do
  not substitute for surface polygons. Preserve separate fairway sections and
  legitimate islands and gaps. No invented tees, greens, bunkers or ponds.
- [ ] Never flag zero or one bunkers, or zero water, merely from feature counts.
  No mapped fairway produces one source-bound review task, including on par
  threes; a legitimate absence can be confirmed once. Tees and target greens
  always require mapped areas. Do not require completeness review of every hole
  before an ordinary import. Unverified coverage is not a detected defect.
- [ ] Choose the longest/back tee among tees demonstrably belonging to the hole.
  Longest does not mean the furthest arbitrary tee in the surrounding area.
  Ambiguous ownership blocks publication. Keep one playable tee per hole;
  player-selectable tee sets are outside this implementation.
- [ ] A package ships only its selected layout (owner decision 2026-12-02,
  supersedes preserving neighbouring layouts). Interwoven or adjoining layouts,
  whether shipped separately or not, are separate worlds; reproduce only the
  design that this layout's play needs. Every golf surface (green, fairway,
  bunker, tee, pin, hole line, practice or range area) not associated with one
  of this layout's holes is left out and becomes ordinary ground. Shared greens
  and water that a hole actually uses stay. Natural features stay: terrain,
  water, vegetation. Terrain is not reshaped where a stripped feature was: a
  bunker hollow or raised green stays as grassy relief. All layouts' features
  remain import-time evidence (association, routing constraints) and never
  enter the package.
- [ ] Packages and committed files are anonymous (owner decision 2026-12-02,
  supersedes keeping OSM provenance in packages). They hold a neutral ID,
  local metres and authored settings: no real name, latitude/longitude,
  geographic origin, OSM element ID/version, OSM-numbered feature or hole
  reference, source URL or identifying review evidence. The only link back
  is the gitignored lookup (section 3), as small as re-importing allows.
  Attribution and licence notices stay. This lowers exposure; it does not
  make a course unidentifiable (see the legal research).
- [ ] Permit estimated vegetation structure and honestly labelled coarse
  terrain. Do not invent fine green contours when the elevation source lacks
  them. Never describe inferred tree trunks as surveyed positions.
- [ ] Remove the RGB/CIR aerial shape-detection path from the finished importer,
  including Danish-specific classifiers and species inference. Retain useful
  existing mathematics and tests as shared helpers, not unreachable code.
- [ ] Imported geometry contains heights and shapes, not tree species, green
  speeds, rough-height tuning, climate guesses or difficulty adjustments.
  Preserve manual course settings independently and never overwrite them on
  reimport. Create a complete editable profile on a course's first import.
- [ ] Leave renderer algorithms, shaders, art, lighting, model generation and
  the scene-to-TV pipeline unchanged. Loaders and assembly may supply different
  data through the existing game/renderer boundary. Test placement through the
  real camera; do not fix a bad import by changing how it is drawn.

## 2. Implementation map and baseline

Read the header purpose comments before editing the associated systems. Follow
[content rules](../content_rules.md), [gameplay rules](../gameplay_rules.md),
[networking rules](../networking_rules.md), [rendering rules](../rendering_rules.md)
and [development procedures](../development.md).

| Work | Existing entry points |
|---|---|
| Acquisition, grouping and conversion | tooling/osm_import/osm_golf_convert.py |
| Terrain and projection | osm_dhm.py, osm_elevation.py, osm_ground.py |
| Areas, paths and arrival | osm_outline.py, osm_cart_paths.py, osm_bus_stop.py |
| Evidence and import checks | osm_audit.py, osm_checks.py, verify_osm_import.py |
| Source publication | osm_publish.py |
| Course authoring | tooling/hole_editor/hole-editor.html, test_serialization.cjs |
| Course parsing and assembly | src/game/course_loader.*, course_world_loader.*, hole_loader.*, course_session.*, play_area.* |
| Actual ground and relief | src/physics/ground_mesh.*, land_relief.*, material_zone.*, ground_pad.*, terrain.* |
| Distribution | tooling/release/, tooling/net/dev.ps1, server/README.md, server/hosting.md |

- [ ] Freeze the 18 currently shipped courses as baseline inputs for this work.
  Do not edit generated courses to hide failures. Record source checksums,
  loaded geometry hashes, representative shot/walk/cart results and known
  suspicious locations in small test fixtures with the required licences.
- [ ] Record timings separately for acquisition, normalization, compilation,
  checks, compression, transfer, decode and actual play-area construction.
  Measure fresh instances as well as warm repeats. Record vector capacities,
  decoded bytes and peak module memory, not just compressed package size.

## 3. Data ownership and authoring layout

Keep four distinct inputs per registered course. Paths below are proposed new
files, not claims about files that already exist. Only 2 and 3 are committed
or shipped; they are anonymous (section 1).

1. tooling/osm_import/.local/course_identity.json (gitignored, never committed
   or shipped): per public ID, a point inside the course (latitude/longitude),
   plus the layout's hole selection only where several layouts share that
   area. Nothing else: no name, URL or copied metadata. The importer finds
   the course polygon and its holes from these, so source locks, acquisition
   options and the OSM-ID-to-feature map it keeps for stable re-imports live
   beside it under .local/ or in the gitignored cache. It is not required to
   load, play or deploy a package. Back it up outside the repo: losing it
   loses the way to re-import.
2. The course's normalized geometry: typed areas with stable neutral feature
   IDs, hole routing, tee/green references, terrain, vegetation structure and
   mapped props, in local metres from an anonymous origin. Store each physical
   area once. Hole association is a reference, not a duplicate polygon.
3. assets/world/courses/<safe_id>/profile.json: authored play and environment
   settings, presentation references, species assignments and supported overrides.
4. tooling/osm_import/.local/review/<safe_id>.json (gitignored):
   fairway-absence confirmations, reviewed evidence and source-bound findings.
   It is neither gameplay tuning nor permission to fabricate a required surface.

- [ ] Define and validate explicit schemas. Physical geometry contains metres,
  surface types and neutral IDs. Map OSM IDs and versions to neutral feature
  IDs locally so a feature keeps its identity after an OSM edit. Do not retain
  contributor usernames or personal metadata.
- [ ] Remove what the current import writes into shipped files: the world's
  course `source.osm_ref`, hole `source.tee_latlon`/`pin_latlon` and
  `hole_way`, and every `osm_ref` on areas, paths, fences and shortcuts (the
  hole editor shows and writes them too). Keep `source` labels (osm, generated,
  manual): they say how a feature was made, not where. The sky needs a place
  on Earth (`projection.origin_lat`/`origin_lon`, game/sky_clock.h): ship it
  rounded to whole degrees, about 4 minutes of solar time and half a degree
  of sun height, which covers dozens of courses. Real-name course IDs and
  folders are renamed by the package conversion in
  [courses as server data](course_tables.md). The per-course blocks of
  tooling/osm_import/osm_golf_config.json (hole line way IDs, real-name keys)
  move to the local lookup; shared tuning stays committed. Committed test
  fixtures, comments and docs use local metres, renumbered IDs and neutral
  names, never real OSM IDs, coordinates or club names.
- [ ] Keep routing, par and hole numbers as factual metadata. A missing par or
  ambiguous order is a mapping task, not a length-based invented scorecard.
- [ ] Do not add unused rough-height or other tuning keys. Existing modeled
  play parameters belong in the profile; unsupported new grass/physics controls
  are outside this importer work. No auto-derived climate API is required.
- [ ] Apply deterministic profile species assignments after geometry import.
  Use stable vegetation feature IDs and authored palette weights. Tree totals,
  positions and estimated canopy heights remain independent of species choice.
  Unknown/missing profile references fail validation instead of silently falling
  back to another species or green.
- [ ] Preserve explicit trunk/crown dimensions for the unchanged baseline
  conversion. For newly estimated canopy trees, resolve unobserved trunk and
  crown-base proportions from authored data; report that they are estimates.
- [ ] Preserve intentional geometry touch-ups separately, tied to source IDs
  and input hashes. Required surface corrections must be made in OSM; a local
  override cannot bypass the mapped-polygon requirement. Permit explicit
  selection of an existing tee/green and an authored cup position inside its
  target green. Conflicting overrides fail with a focused explanation.
- [ ] Update the editor's project save behavior to preserve profiles, evidence
  and source IDs. Imported required shapes are inspectable with an OSM edit
  link; arbitrary local edits cannot turn them into publishable mapped shapes.
  Keep ordinary authoring of the scripted practice ground functional.

## 4. Stages, commands and reproducibility

Split the converter into modules with one job and a small CLI orchestrator.
Reuse osm_outline and existing JSON/content helpers; do not duplicate geometry
logic in Python, C++ checking tools and the renderer.

The dependency graph is acquisition -> normalized observations -> associations
and geometry -> profile application -> shared-game checks -> package -> deploy.
Reports depend on evidence and compiled geometry; they do not alter either.

- [ ] Keep osm_golf_convert.py as the command entry point, with subcommands:
  register, build, refresh-osm, refresh-terrain, refresh-canopy, refresh-references,
  batch, check and review. Add explicit --osm-file and --offline inputs.
  Registration by name/location returns candidates when identity is ambiguous;
  it never picks a different course merely because the name matches.
- [ ] Register the OSM type/ID, layout identity and stable projection anchor
  once. A vertex-weighted centroid must not move the entire local coordinate
  frame when somebody adds OSM points. Normalize dateline crossings explicitly.
  All geometry, terrain, canopy and diagnostics use one shared transform.
- [ ] Key stages by input bytes, normalized source descriptors, algorithm/schema
  versions, source locks, profile digest where relevant, and deterministic seeds.
  Key fetching separately from compilation. Retrieval timestamps belong in the
  audit trail, not deterministic output bytes.
- [ ] A warm build of identical inputs performs zero network requests and
  emits byte-identical packages. Changes to the profile do not refetch OSM or
  rasters; OSM edits do not automatically refetch unchanged terrain/canopy.
- [ ] Every command produces structured progress, elapsed time, bytes, cache
  hits and the stage currently running. SIGINT and failures preserve completed
  cached work and leave the currently playable package untouched.
- [ ] Use bounded retries with jitter and Retry-After support. Default to two
  concurrent requests per host, at most three attempts per resource and a
  120-second total budget for small query acquisition. Downloads are resumable
  where supported and display progress; no unbounded exponential wait loops.
- [ ] Use a default 32 GiB disposable acquisition-cache budget, configurable in
  tooling data. Evict least-recently-used unpinned tiles/extracts. Keep per-course
  source locks, compact snapshots and installed packages outside that eviction
  pool. Never cache tokens in URLs, logs or manifests.

## 5. OSM acquisition without hosting

- [ ] Consolidate a course's required data into bounded requests with complete
  referenced ways and relevant multipolygons. Include adjacent layouts and
  arrival context without assigning all their features to the selected holes.
  Retain version metadata and the response's source timestamp.
- [ ] Use cached Overpass snapshots for one-off imports. Use automatically
  downloaded Geofabrik regional PBFs for explicit batches or when ten or more
  selected courses share a region. Extract small course snapshots once with
  pyosmium; do not scan a whole country for every subsequent build.
- [ ] Select the smallest suitable published regional extract, use matching
  regional updates when refreshing it, and preserve complete relation members.
  Use consistent snapshots; do not combine arbitrary change files with a base
  that lacks their referenced objects. No planet-wide replication daemon.
- [ ] An unavailable service does not silently substitute stale data. An
  offline build uses its recorded locks. Refresh failure reports the cached
  timestamp and leaves the existing snapshot/package unchanged.
- [ ] A saved JOSM file supports immediate local iteration without replication
  delay. Honor additions, changed IDs and deletions. Rebuild the coherent
  course snapshot rather than merging deletions into stale response fragments.
- [ ] Never upload OSM edits automatically. Generate editor links and a mapping
  checklist. The main OSM editing API is not the routine import backend.

## 6. Terrain sources and the unified-source evaluation

Use one raster normalization layer. Do not fetch raw LAS/LAZ or add PDAL.
Initial supported sources are DHM/Terrain, USGS 3DEP terrain, GEDTM30, and a
Mapterhorn adapter. Mapterhorn is evaluated first as the shared access path
that can eliminate further country-specific acquisition code.

- [ ] Use a versioned source registry with actual coverage, bare-earth/surface
  classification, acquisition date, source resolution, vertical reference,
  nodata representation, licence, attribution, endpoint and checksum/ETag.
  An administrative bounding box is not proof of data coverage.
- [ ] Prefer verified high-resolution bare-earth terrain. For 3DEP query the
  National Map catalog automatically, choosing suitable seamless 1 m terrain
  before project-based 1 m terrain. Ready-made rasters are sufficient; no raw
  point-cloud preprocessing. Use free government downloads, not Requester Pays.
- [ ] Mapterhorn: read its versioned source catalog, coverage, attribution and
  highest available tiles; decode its 512-pixel lossless WebP Terrarium values
  with Pillow. Reuse the mathematical tile-coordinate helpers, accounting for
  the different tile size. Cache tiles; do not download regional archives in
  full or assume low-zoom planet tiles contain detailed terrain.
- [ ] Inspect and lock the upstream encoding policy. At the research revision,
  rounding steps were 0.015625 m at z17, 0.03125 m at z16 and 0.0625 m at z15.
  Lossless WebP does not remove that upstream quantization. Record pixel spacing
  on the ground and true source resolution separately from nominal tile zoom.
- [ ] Compare Mapterhorn and direct national rasters for identical footprints
  in Denmark and the US. Transform datums and sample identically first. It may
  replace the direct source for a source/zoom combination only when p95 absolute
  height disagreement is <= 0.02 m, p95 gradient disagreement over 2 m is <=
  0.005 m/m, no seam exceeds 0.05 m, and all final-world checks pass. These are
  conversion acceptance thresholds, not claims of survey accuracy. Persist
  accepted source/zoom policies in tested registry data; otherwise use direct
  DHM/3DEP without requesting an owner choice.
- [ ] Do not treat an unverified mixed-source tile as measured green terrain.
  Where source precision, datum or nodata handling cannot be established, use
  the explicit coarse global path and emit TERRAIN_DETAIL_LIMITED. Mapterhorn's
  global Copernicus fallback is a surface model; do not mislabel it bare earth.
- [ ] Use GEDTM30 as the bare-earth global fallback, locked to a published
  release with licence and checksums. Compare it with the current Terrarium
  inputs on Danish control footprints. It remains coarse, even if resampled
  onto a fine grid. No fabricated microcontours, flat-zero fallback or silent
  substitution of FABDEM/non-commercial data.
- [ ] Fetch only intersecting raster windows plus the interpolation halo using
  Rasterio/GDAL. Use HTTP range reads when supported; otherwise cache the
  smallest necessary source tile with explicit download progress. Use native
  raster PMTiles support only when present in the locked GDAL build; ordinary
  cached ZXY tiles remain the supported Mapterhorn route. Add no custom archive
  parser or additional PMTiles dependency in this implementation.
- [ ] Preserve current 2 m detailed ground sampling and whole-centimetre values
  initially. Do not simultaneously introduce area averaging, adaptive physics
  grids, coarse outer terrain or coarser quantization. Source-processing changes
  require separate before/after geometry and simulation checks.
- [ ] Resolve units and horizontal/vertical references before merging sources.
  Choose one consistent high-resolution source over each green plus its relief
  blending neighborhood. Do not conceal datum offsets by smoothing them.
- [ ] Replace flattened row-sequence gap filling with spatial validity masks.
  Fill only isolated holes <= one output cell, with valid surrounding support,
  and record the filled cells. Larger gaps in required playable land are errors.
  Zero and negative real elevations are valid; no Denmark-specific lower-height
  cutoff may become a universal rule. Treat water nodata as missing evidence,
  not an observed pond bed. Keep the existing reviewed-dropout protections.
- [ ] Denoised playable ground (owner decision 2026-11-30; an exception to
  preserving current ground building, with its own before/after checks). Keep
  every real feature: the hole's shape, steep hills and banks, mounds, swales,
  green contours and the small real undulation that makes ground feel natural.
  Remove noise: bumps from the measurement, not the course (sensor scatter,
  vegetation left in the terrain, steps and facets between 2 m cells). The
  filter decides by height and size together: detail below the noise floor
  over short distances goes; anything taller or wider stays, however steep. It
  preserves edges, never blurs: real bunker lips, banks and steep slopes are
  not rounded away. Mown surfaces (fairways, greens, tees) are denoised more
  strongly; rough and natural ground keep more texture.
  - The numbers are measured, not guessed: the noise floor from the terrain
    source's published vertical accuracy and from the bump heights measured on
    mown fairways. They are data in the ground tuning, adjustable live in the
    F2 panel, and the owner approves them from before/after views of chosen
    holes.
  - Denoising is part of building the ground (the game's ground build, not a
    per-course import setting), so it applies to every course without
    reimporting.
  - Acceptance: a cart driven by the game's own physics at full speed in
    several directions never tips on fairway, rough or cart path where the
    slope alone would not tip it; real features above the noise floor (hills,
    banks, green contours) keep their height within a small tolerance; the
    quarry and steep-slope fixtures are unchanged. A failure is an
    implementation failure, not a reason to relax the limits.

## 7. Strict geometry and longest/back tee selection

- [ ] Build a world feature registry before hole assignment, covering every
  layout in the area so association can tell them apart. Each hole has an explicit target-green ID,
  routing-way ID, selected tee-area ID and associated surface IDs. One green
  polygon may serve multiple holes only with explicit shared-green evidence;
  those holes still require distinct valid cup positions.
- [ ] Require routings with unambiguous hole numbers and par. Orient a route
  using its target green and tee evidence; no route slicing or distance-based
  automatic numbering when the actual layout is unknown.
- [ ] Require closed tee/green/fairway/bunker/water areas or complete OSM
  multipolygons. Report point-only golf features, open rings and unsupported
  waterway centreline-only features as mapping tasks. Do not buffer them into
  invented surface footprints. Preserve inner rings by decomposing them into
  exact nonoverlapping supported pieces while retaining the common feature ID.
- [ ] Associate tee areas using explicit hole refs/membership first, then the
  opening segment and competing adjacent routes. Unnumbered tees are accepted
  only when their geometric association is unique. If two holes plausibly own
  a tee, block with TEE_ASSOCIATION_AMBIGUOUS. Remove nearest-distance-plus-60 m
  candidate admission and the rule that any distant singleton is trustworthy.
- [ ] Among confirmed tees, select the one with the longest valid routed length
  to the target green. Prefer explicit matching tee-set identity across holes;
  never equate a particular colour with back tees worldwide. Record the chosen
  set and every eligible alternative. Break genuinely equivalent ties by stable
  OSM ID. Non-equivalent set ambiguity blocks publication.
- [ ] Put the playable tee point inside its mapped tee area, using an explicitly
  mapped tee marker where present and otherwise a deterministic interior point.
  Retain the measured footprint and mark the point-placement derivation. A hole
  line's start alone is not a mapped tee. The game's tee-box/pad/sign placement
  must be checked against the selected footprint, terrain and surrounding
  solids. Never move a tee or erase trees just to create an opening corridor.
- [ ] Preserve explicit OSM surface observations on each tee: grass,
  artificial_turf, other mapped material, or unknown. golf=tee does not itself
  establish an artificial mat or constructed platform. Do not infer construction
  from a rectangular outline. Keep per-tee authored construction overrides
  separate from observed surface; a course default may seed them but cannot
  erase mixed tees. The existing runtime tile/mat object is a game fixture,
  not evidence that OSM contains a surveyed platform. Consuming new construction
  metadata in rendering/ground shaping needs its own scoped implementation.
- [ ] Select the target green from explicit association or a unique route-end
  match. A pin on any nearby green is not a successful target check.
- [ ] Publish only the selected layout's features (section 1). Replace the
  current boundary-based and ref-distance-based foreign-feature dropping in
  osm_golf_convert.py with this one association rule: a feature ships when a
  hole of this layout references it, whatever course polygon it lies in. An
  unassociated feature is reported in the import summary by kind and count,
  never silently attached to the nearest hole.
- [ ] Use a mapped pin when valid; otherwise choose a deterministic interior cup
  position on the confirmed target green, identify it as a game cup placement,
  and check its neighborhood. This never creates a green polygon or claims to
  reproduce the current real-world cup cut. Profile overrides remain inside
  the same target green.
- [ ] Remove generated fairway corridors, minimum-area growth, circular green
  fallbacks and proximity-based joining that changes physical boundaries.
  Simplification may remove exact duplicates and numerically redundant collinear
  points only; additional simplification must stay within 0.10 m boundary error,
  preserve topology and area within 0.5%, and never close mapped gaps. Retain the
  original OSM polygon for comparison. Validate the game's rounded outlines too.
- [ ] A fairway marked absent requires a reason and evidence reference in the
  per-hole review record. Tie it to that hole's routing, relevant surface
  observations and reference versions. Geometry/reference changes invalidate
  affected confirmations; unrelated species or presentation edits do not.
  The review command records absence, never invents an area or silences a
  conflicting mapped polygon. No equivalent absence review is mandatory for
  bunker or water. One mapped fairway/bunker/water proves presence, not complete
  coverage; do not describe it as independently verified completeness.

## 8. Canopy and vegetation structure

- [ ] Acquire the published Meta/WRI global canopy product and its observation
  footprints automatically. Use the data product, not the model or a new local
  ML framework. Cache original rasters and normalized windows; retain dates,
  valid coverage and whether heights are estimates. Do not import species,
  leaf type or seasonal appearance from canopy or OSM species tags.
- [ ] Keep mapped tree nodes and vegetation areas as separate observations.
  Align canopy and terrain grids explicitly. Canopy height is already height
  above ground; do not subtract terrain again.
- [ ] Generate deterministic canopy components, local maxima and crown extents
  with numpy/scipy. Use fixed, data-configured smoothing and peak-separation
  parameters, stable tie-breaking and stable component IDs. Detect on windows
  with overlap, then deduplicate seams before clipping the final extent.
- [ ] Produce generic position, total-height estimate and crown-footprint/radius
  estimates. Connected crowns do not establish an exact tree count or trunk
  position. Keep mapped nodes as positional anchors; match them to canopy
  support before adding candidates. Avoid producing two trees from one mapped
  node plus its matching maximum.
- [ ] Initial extraction parameters: 1 m analysis cells, 1.5 m smoothing scale,
  2 m candidate-height threshold, 4 square-metre minimum crown component and
  3 m node-to-canopy matching radius. Store them in importer data, not struct
  defaults. They are candidate rules, not proof that short vegetation is absent.
  Adjust them autonomously against the fixture gates below, recording the
  settings and the before/after coverage/count metrics.
- [ ] If canopy is unavailable or invalid, retain mapped trees and generate
  explicitly synthetic woodland fill from the existing authored density and a
  fixed seed. Never label missing canopy as treeless ground. No silent per-hole
  truncation to a tree cap; resource-limit failures produce an error and report.
- [ ] Report substantial canopy with no corresponding mapped vegetation as
  CANOPY_UNMAPPED, and disagreement at mapped trees as CANOPY_OSM_CONFLICT with
  observation ages. Do not automatically delete mapped trees because an older
  raster is empty. Buildings, open water and inferred trunk positions require
  conflict checks; legitimate crown overhang is not itself a contradiction.
- [ ] Validate reconstruction by rasterizing its estimated crowns back onto the
  observed canopy mask. On valid fixture regions require >= 90% canopy coverage
  recall, <= 10% generated crown area outside support and no duplicate seam
  trees. These measure reconstruction of the input estimate, not survey truth.
  Keep open fairway gaps open. Conflicts remain diagnostics, not forced repairs.
- [ ] Store explicit generated instances in the authoritative package. Replacing
  them with seed-only regeneration is outside the lossless storage phase.
  They are published anonymously with the course data (section 13).

## 9. Paths, crossings and arrival

- [ ] Retain OSM path/road geometry, refs, widths when mapped, bridge, layer,
  tunnel and relevant access evidence. Preserve observed versus generated
  portions through gap filling, routing, simplification and smoothing; short
  inferred segments cannot inherit an OSM label by majority vote.
- [ ] Remove aerial path candidates. Known water is a hard constraint for
  invented connectors. A finite routing cost is not evidence of a bridge.
  Validate the entire final path footprint, including width and rounded water
  boundaries, after every geometry-changing stage.
- [ ] A mapped crossing needs compatible evidence and supported physical
  geometry. Where the current game cannot represent its bridge/layer correctly,
  emit CROSSING_UNSUPPORTED and block a required connection. Do not automatically
  manufacture a path slab at water level. This plan does not implement new
  bridge rendering or a second collision system.
- [ ] Keep generated arrival and short necessary connectors separately labelled
  as game infrastructure. They must obey water, mapped surfaces and solids and
  cannot be represented as real surveyed roads. Preserve the existing justified
  cart-path width tuning instead of claiming it came from OSM.
- [ ] No generated or routed path crosses a teeing area or its tee box (owner
  decision 2026-11-30): tees are impassable to routing, not just costly, and
  a path runs round them. A mapped OSM path that crosses a tee is a finding to
  map, not something to build. The game no longer moves a tee's hole sign off
  a path (`docs/todo/tee_sign_paths.md`), so a path through a tee would run
  through its sign.
- [ ] Ship a mapped path only where this layout uses it (section 1). The cart
  network already keeps only the cells its routes lay (osm_cart_paths.py
  build_network: arrival to first tee, tee to green, green to next tee), so a
  path used by an interwoven layout alone does not ship; keep that. Walking
  shortcuts today take any footpath near a route reference
  (`max_path_distance_from_holes`), which admits other layouts' footpaths:
  require both ends of a shortcut to join this layout's network, tees or
  greens. Routing still treats every layout's greens, tees and bunkers as
  blocked (real carts do not cross them), although only this layout's ship.
- [ ] Research before choosing tuning, on the Himmerland (New with the
  unshipped Old Course) and Mollerup (pitch and putt inside) fixtures: mapped
  path length available, shipped and dropped per layout; paths both layouts
  share; generated connectors that replace a dropped mapped path; and
  shortcuts admitted under the current and the both-ends rule. Acceptance:
  every tee and green reachable on foot and by cart; no shipped path serves
  only another layout; no generated connector crosses a stripped green, tee
  or bunker; no route detours more than the current network's longest
  tee-to-tee leg because a shared path was dropped. Record the numbers here.
- [ ] Check bus footprint, door approach, tee access, walking reachability and
  cart reachability on the final built world. Do not require a continuous paved
  cart path on a course whose ground is legitimately traversable. Distinguish
  inaccessible terrain from missing path paint. No plausible arrival is an
  explicit error, not a hidden course-specific placement patch.

## 10. Independent reference data and missing-feature checks

OSM is the chosen geometry database, not a complete inventory of every course.
Sources derived from the same OSM snapshot are not independent confirmation.

- [ ] Normalize optional references into records containing course/layout ID,
  tee-set ID, hole number, quantity, value, units, date, source URL, source
  digest, licence and field-level upstream origin. Quantities include par,
  routed length, green area/depth, bunker count, water count and feature
  location. Unknown is null, never zero. Keep references outside runtime packs.
- [ ] Add an automatic yardage-hub CSV snapshot adapter for the US, using OSM
  IDs where available. Its provenance can distinguish published-scorecard
  yardages from OSM-derived pars. Add a generic JSON/CSV reference input using
  the same schema, plus the current scorecard fixtures. Do not add an API SDK.
- [ ] OpenGolfAPI is an optional query adapter for course/tee/scorecard records,
  cached and read-only. Only fields with identifiable upstream evidence can
  become independent checks. Match by OSM ID and layout before geographic/name
  matching; ambiguous matches remain unmatched. Do not ingest descriptions,
  weather, ratings or business data into geometric truth.
- [ ] Compare routed length with the matching back-tee set, in metres, using
  the existing warning/error tolerances as initial data. Preserve doglegs;
  straight tee-to-pin distance and a database's differently coloured tee are
  not valid substitutes. A total-yardage mismatch does not identify which
  hole is wrong. Missing or mismatched tee-set evidence is a warning.
- [ ] Count physical bunkers before runtime decomposition or rounding. Keep
  a source feature count and a spatial connected-component count separately.
  Shared greens/water and a bunker split into OSM ways need explicit treatment;
  polygon count is not automatically real-world feature count.
- [ ] An independent guide stating two bunkers where OSM has zero yields
  MAPPED_FEATURE_MISSING, links to the evidence and blocks a conflicting absence
  confirmation. With no independent inventory, report coverage UNKNOWN; do not
  claim to have verified that every bunker is mapped.
- [ ] Use club websites/scorecard links for evidence discovery. Automatically
  extract only structured data with verified reuse rights and a supported
  format. A public diagram or free consumer app is not an open-data licence.
  Keep unlicensed images/PDFs out of the repo and packages; link them for human
  review. Do not add OCR or scraping of closed services. An independent imagery
  checker is evaluated separately below; it never supplies playable polygons.
- [ ] A manual reference observation records a concise measurement and its
  evidence/rights basis. It does not copy a whole proprietary course database.
  Machine-extracted observations remain candidates until their source schema
  and independent provenance are validated.
- [ ] Generate suspected missing-feature tasks only from actual evidence.
  Canopy can flag vegetation. A route with no fairway or an OSM bunker node
  without an area can flag mapping gaps. Terrain alone cannot reliably label
  a depression as water, or identify mowing boundaries and sand bunkers.

### Independent imagery checker: feasibility before adoption

The owner wants a standalone OSM mapping assistant to identify specific mapping
work across a course list, not a mandatory visual review of every hole. It checks
OSM against imagery and presents proposed corrections to a mapper. Its imagery,
models and predictions are not game/importer inputs. After reviewed OSM edits,
the importer refreshes ordinary upstream OSM data. Implementing the assistant is
a separate tooling track; importer correctness never depends on its availability.

- [ ] Benchmark the existing statistical aerial reader before replacing it.
  osm_aerial.Cover fits a local grass signature; hole_cover applies feature
  rules, not pretrained neural weights. Retain it as an assistant baseline where
  RGB/NIR/height inputs exist, with independent per-class execution. Remove its
  fairway-signature early return as a condition for bunker/water evaluation.
  Do not carry its corridor and minimum-area exclusions into completeness claims.
  Synthetic AerialTests verify rule behavior, not real-world detection accuracy.
- [ ] Start learned detection with one shared multiclass semantic-segmentation
  model using RGB, with fairway, green, tee, bunker, water and background outputs.
  A U-Net-style shared encoder/decoder is the initial architecture to benchmark;
  select explicitly licensed pretrained initialization rather than training all
  visual features from scratch. Class-specific losses, thresholds and finding
  rules remain independent. A weak class abstains without suppressing others.
  Add a specialist model only for a measured persistent class-specific failure.
- [ ] Use optional NIR/height rules as additional observations where available;
  RGB remains the common learned input. Do not invent a missing infrared band
  or require a separate national model. Compare whole course footprints using
  overlapping georeferenced tiles; use routing only for later hole association,
  not as a hard mask that makes off-route missing features invisible. Predict
  from imagery without feeding the tested OSM surface masks into the detector.
- [ ] Split imagery acquisition from detection through a common source registry:
  footprints, licence/OSM permission, native GSD, bands, dates, alignment quality
  and protocol configuration. Reuse WMS/WMTS/COG readers. Start with Denmark and
  NAIP, then PDOK to test cross-source generalization before adding a long tail
  of countries. Validate each newly supported imagery domain on held-out data;
  geographic boundaries alone do not require a different model or runtime.
- [ ] Prefer clearly open national imagery where practical and a global source
  only where existing public terms already permit this exact free workflow.
  Do not contact Mapbox or other providers for negotiated permission as a plan
  dependency. Mapbox is not selected while automated OSM inference/training
  permission and free access remain unestablished. Country-source additions
  belong solely to the assistant and do not enlarge game/importer dependencies.
- [ ] Evaluate imagery permissions for OSM mapping assistance, not distribution
  in a commercial game. OSM-specific tracing/extraction grants are relevant;
  do not exclude a provider solely because commercial game extraction is barred.
  Verify automated inference, API access and any training separately. Human
  tracing permission alone does not establish batch ML permission. No image or
  prediction bypasses OSM review by entering a game package directly. Start with
  public-domain NAIP in the contiguous US and compatible Danish orthophotos.
  Persist crops/cache only as permitted; no imagery redistribution requirement.
  Key permitted caches by footprint/date; unsupported regions remain unknown without
  generating one warning per hole. No paid imagery or assumed global coverage.
- [ ] Evaluate candidate models under permissions applicable to this OSM mapping
  tool; verify code, weights, training imagery and any intended sharing separately.
  Do not infer the tool's permission from the game's commercial distribution.
  Model runtimes/weights are not yet approved dependencies. Keep findings and
  review state in the assistant; the importer/game needs no ML runtime or output.
  The main importer implementation proceeds without a model
  until both licensing and measured discrepancy accuracy qualify one.
- [ ] Detect spatial instances/masks independently of the OSM polygons being
  tested. Compare unmatched bunker/water candidates and substantial unmatched
  fairway/green regions, with image-registration tolerance and acquisition-date
  evidence. Counts and total areas are supporting measurements only: matching
  counts cannot detect swapped positions, and a net area can hide two errors.
  Never classify every low-confidence model omission as incorrect OSM.
- [ ] Quality-screen shadow, cloud, season, resolution and date changes before
  comparison. Poor evidence abstains with course-level coverage status. Model
  negative output does not certify feature absence. Repeated crops/augmentations
  of one image are not independent corroboration. Group duplicates into one
  localized finding with an image crop, OSM overlay, dates and edit link.
- [ ] Validate on geographically held-out, manually adjudicated courses,
  including correctly mapped controls, real missing features and wrong shapes.
  Include dry/wet, dormant/green turf, shadows and genuine zero-hazard holes.
  Artificially deleting polygons helps regression testing but cannot replace
  independent labels. Report issue-level precision, recall, false findings per
  correct course and abstention/coverage separately by class and imagery domain.
- [ ] Target at least 95% actionable-warning precision and at most one false
  finding per ten correct courses in each supported domain/class. Treat these
  as proposed engineering gates to measure, not achieved model performance.
  Report recall at that operating point; do not hide missed defects by tuning
  every difficult image into abstention. An underpowered benchmark cannot qualify
  a domain. Failed classes stay disabled; no promise of zero missed features.
- [ ] ML findings are review candidates, never automatic OSM edits or hard
  geometry errors. Confirm a candidate once, fix OSM or reject it with a reason,
  then invalidate only when its relevant evidence changes. Preserve a random
  audit sample of unflagged imports to estimate missed defects during development;
  the owner need not inspect every imported hole in routine operation.

## 11. Findings and publication policy

- [ ] Each finding contains code, severity, course/hole, local and WGS84
  location, involved feature IDs, observations and source dates, actual decision,
  measured values/units, rule and threshold, alternatives considered, remaining
  uncertainty and the specific mapping/review action. Do not invent confidence
  percentages; use evidence categories until they are calibrated.
- [ ] Findings distinguish observations from hypotheses. For example, report
  the selected tee's measured displacement, then its unsupported ownership;
  never say the game uses the line start when it selected another tee.
- [ ] Stable finding IDs hash the rule version and relevant inputs. Reviewed
  exceptions need a reason and exact input binding, not a course-wide ignore.
  Hard requirements such as missing tee/green polygons cannot be waived by a
  generic warning acknowledgement.
- [ ] Errors block installation and deploy activation: missing mandatory
  tee/green polygons, unresolved no-fairway review, ambiguous hole identity/tee/green association,
  broken geometry, invalid profile references, unresolved required terrain,
  unsupported mandatory crossings, impossible arrival and invalid built ground.
- [ ] Warnings describe suspected discrepancies and limited terrain/canopy
  fidelity. A coarse terrain source does not by itself block an otherwise valid
  course, but the report must say that green contours are unmeasured. Unknown
  independent references are informational, not invented successful checks.
- [ ] Keep coverage status separate from the actionable queue. No bunker/water
  count heuristics, minimum expected count, per-hole UNKNOWN warning, or mandatory
  blanket review. Report a new no-fairway case once until reviewed. Existing
  polygons with no specific defect evidence produce no missing-feature finding.
  Independent contradictions and qualified imagery candidates identify what to
  investigate; neither an empty queue nor a mapped polygon certifies completeness.
- [ ] Emit report.json, a concise report.md, code-drawn per-hole SVG diagnostics,
  hillshade/slope/provenance maps and a mapping checklist with OSM edit links.
  Sort actionable errors first. All reports describe the actual selected and
  built geometry, with original versus transformed outlines available.
- [ ] Failed imports retain their candidate and diagnostics outside playable
  assets. Installation switches an immutable revision pointer atomically only
  after checks pass. No half-updated course directories or deletion of manually
  authored settings. Repeated failed builds do not corrupt the prior revision.

## 12. Check the world the game actually builds

- [ ] Add a GL-free native golfpp-course-check target that uses shared course
  assembly, relieved_land, rounded_outline, build_ground, sample_area and the
  one solids list. Its implementation must not reproduce the ground builder
  independently in Python. Export machine-readable observations for reports.
- [ ] Check raw and built geometry: projection direction/scale, area validity,
  hole pairing, target-green membership, mapped tee/pad containment, local
  slopes/normals, seams, terrain validity and boundary clamping.
- [ ] Compare source terrain with the final shaped/carved ground. Detect
  connected-water excavations and extreme cuts beyond the intended bank,
  unsupported or submerged paths, buried props and pads with steep transitions.
  Keep real quarries, steep natural slopes and legitimate shared greens as
  fixtures; warnings must not automatically flatten them.
- [ ] Check cup support, green-edge and cup-neighborhood slopes at 2 m and 6 m
  scales, and roughness against the baseline distributions. Report steep or
  unusual features as evidence, not an automatic change in green tuning.
- [ ] Simulate fixed-seed tee/approach probes and putts from eight supported
  points around each cup. Error on non-finite states, invalid surface contacts,
  physically unsupported cups and failures to settle within simulation limits.
  A missed shot, hard putt or roll off a legitimate slope is not an error.
- [ ] Walk and drive the required access routes using the actual movement
  rules. Project tee-box, cup and sign placement through the existing camera
  helpers; wrong orientation/sign fixtures must fail. No renderer redesign.
- [ ] Add before/after revision metrics for each hole: selected references,
  lengths, surface area/counts, source resolution, height/slope changes,
  vegetation coverage and resource size. A successful parse is not proof of
  fidelity. Use source-independent reference data where available.

## 13. Licensing, dependencies and distribution

See [legal research on course layouts](../course_layout_legal_research.md) for
the distinction between free source-data permission and rights in a depicted
layout. Neutral names and permitted sources are required policies, not a claim
of universal legal clearance. This does not add negotiated source licensing or
club-permission steps to implementation.

- [ ] Owner-approved additions for this implementation: Rasterio/GDAL and
  pyosmium in tooling. Reuse numpy, scipy, Pillow and zlib. The core pipeline adds no PyTorch or model
  weights; section 10's checker requires separate dependency approval if qualified.
  No PDAL, paid API, new compression codec or PMTiles utility. Lock tested versions and
  hashes in tooling requirements/build scripts; never download floating code
  while importing a course.
- [ ] Every source descriptor must explicitly permit free commercial use and
  distribution of the required derivatives. Separate source-data permission
  from the download service's terms. Reject non-commercial, no-redistribution,
  unknown-licence and Requester Pays acquisition routes.
- [ ] Apply the commercial-distribution requirement above to shipped game data.
  Assess assistant-only sources against the actual OSM mapping, inference and
  training uses, without requiring imagery redistribution. In both tracks the
  published permission and zero-cost-access rule in section 1 is mandatory.
- [ ] Strip real course/club branding at the publication boundary using an
  allowlisted runtime schema: names, alternate/localized names, operator/brand,
  logos, copied descriptions, contact details, branded URLs and named metadata
  do not enter public manifests, filenames, packages, module rows, distributed
  reports, debug strings or store material. Neither do the location and source
  identifiers listed in section 3. Use neutral stable IDs and authored display
  names, invented rather than derived from the real club or town, and never an
  imitation of the real name. Keep the identity lookup and source evidence
  under .local/, not in checked-in files or published artifacts.
- [ ] Add publication/release checks for identity-map exclusion, forbidden
  names/aliases, latitude/longitude pairs finer than whole degrees and OSM
  element IDs (`way/`, `node/`, `relation/`, and W/N/R-prefixed numbers),
  including decoded compressed payloads, module rows and generated diagnostic
  files. Existing shipped courses are renamed during their package conversion
  in [courses as server data](course_tables.md).
- [ ] Ship required attribution and licence notices unchanged. Provenance is
  kept locally, not shipped (section 1); never claim a source other than the
  real one. Anonymity lowers exposure but is not guaranteed: geometry and
  terrain can be matched against OSM and lidar, and earlier public releases
  and repository history named the courses.
- [ ] Mapterhorn aggregates source licences; it does not replace them with one
  blanket licence. Lock the relevant attribution metadata and original notices.
  If exact contributing sources cannot be resolved, ship the applicable complete
  attribution manifest for that locked dataset. Do not silently discard notices
  for an interpolated seam or substitute an aggregator's branding for the owner.
- [ ] Publish the course data openly and anonymously (owner decision
  2026-12-02, option A in the
  [legal research](../course_layout_legal_research.md#publishing-anonymous-course-data-under-the-odbl)).
  The shipped packages are an ODbL Derivative Database and are the database
  offered under ODbL 4.6(a). Each package and its directory carries the ODbL
  1.0 URI and the "(C) OpenStreetMap contributors" notice (4.2). The release
  site hosts a free download, linked from the credits screen, of every
  shipped course as plain JSON in local metres: the same geometry, generated
  game features (cart paths, tee pads, cup placements) and hand edits the
  package holds, so the binary package format is never the only copy (4.7).
  Keep it in step with every release and course revision.
- [ ] The download also carries the vegetation enriched from the Meta/WRI
  canopy product, anonymously and in the same local metres: every generated
  tree's position, height and crown estimate, labelled as canopy-derived.
  Trees from canopy and OSM are one feature type, so the combined trees are
  shared under ODbL (Horizontal Map Layers and Collective Database
  guidelines); CC BY 4.0 permits that with its attribution kept and the
  changes stated ("tree positions and crowns estimated from the canopy
  height map"). Never ship the canopy rasters, their tile identifiers or
  their georeferencing.
- [ ] Terrain is its own section under its source licence (Danish elevation
  model and Mapterhorn sources, CC BY 4.0 and their manifests) where it holds
  no OSM data. Where the ground is shaped by OSM features (green lifts,
  bunker and water carving), the shaped heights go in the ODbL download too.
  Do not assume the whole archive or game code acquires one blanket licence.
  Never copy proprietary game-course assets.
- [ ] Put real-world corrections into OSM upstream, not only into packages:
  ODbL counts adding or correcting data as never trivial, and upstream fixes
  keep the shared download from being the only home of an improvement.
- [ ] Generate a clearly accessible Credits and licences screen from package
  notices and ship THIRD_PARTY.txt plus package attribution. Replace the growing
  title footer with that discoverable menu entry; retain required OSM and data
  credits in the screen. Per the OSMF attribution guidelines' games section it
  names OpenStreetMap, the ODbL and https://www.openstreetmap.org/copyright,
  credits the canopy and elevation sources with their licences, and links the
  course data download. It names no course, area or source location. This is
  the narrow UI change required by licensing, not a course-rendering task.
  Update content rules to describe this placement.
- [ ] Update content rules when the corresponding implementation lands. Keep
  only the durable policy there; put format details with code. Update code_map,
  tooling/README.md, release scripts and the launch checklist without
  duplicating this plan.

## 14. Regression corpus and verification

- [ ] Extract small licensed fixtures for the displaced first tee and unrelated
  target-green associations reported at Horsens, and the Himmerland par-three
  path crossing mapped water. Include hole-6 missing-bunker reference evidence
  only with its actual rights and uncertainty; a public illustration is not a
  survey. These test general algorithms, never course-ID special cases.
- [ ] Include multiple real tee sets, an unnumbered neighboring tee, a legitimate
  back tee far from the line start, shared greens with different cups, fairway
  islands, multipolygon holes, separate layouts and confirmed surface absence.
- [ ] Interwoven-layout fixtures assert the package holds no surface, tee, pin
  or path of another layout, keeps a shared green a hole uses, and leaves the
  terrain under a stripped feature unchanged.
- [ ] Terrain fixtures cover negative elevations, water nodata, missing tiles,
  vertical-unit/datum errors, mixed source edges, coastal courses, steep real
  slopes, extreme latitudes and the dateline. Keep source uncertainty visible.
- [ ] Canopy fixtures cover mapped/unmapped isolated trees, continuous woodland,
  open gaps, buildings, crown overhang, old/new source conflicts and tile seams.
  Species/profile edits must not change imported vegetation structure.
- [ ] Inject wrong X/Z signs, a displaced tee, swapped target greens, missing
  polygons, crossed edges, wrong units, absent terrain blocks, an impossible
  water crossing and a stale absence confirmation. Require specific findings,
  not simply any nonzero exit. Add legitimate controls to measure false alarms.
- [ ] Reference fixtures include independent scorecard lengths, OSM-derived
  copies that must not count as independent, wrong tee colours/units, renovated
  layouts, duplicate bunker ways and unavailable references. Never repair
  geometry automatically to match a possibly stale scorecard.
- [ ] Run existing native tests, importer tests, editor serialization checks and
  native/WASM determinism checks. Use shipped-content tests for actual assets;
  fixtures for gameplay tests. Run existing rendered placement/tree/water checks
  on changed courses only when the imported content affects those pictures.

## 15. Delivery sequence and completion gates

Each phase changes the alpha client, server, content and bindings together as
needed. Temporary implementation steps are not permanent compatibility shims.

| Order | Deliverable | Required completion gate |
|---|---|---|
| 1 | Baselines, evidence fixtures, shared final-world checker | Known defects produce the correct findings; valid unusual geometry survives |
| 2 | Staged acquisition, OSM/PBF and terrain normalization | Automatic download; coherent snapshots; zero-network identical warm rebuild |
| 3 | Strict associations, mapped surfaces and absence review | No generated required surface can be published; exact actionable mapping tasks |
| 4 | Global canopy and independent reference checks | Vegetation fixture gates pass; independent and circular evidence distinguished |
| 5 | Full integration and cleanup | Offline/self-host release works; all tests pass; obsolete paths removed |

- [ ] Run strict candidate imports for all 18 existing courses. Report which are
  publishable and which need mapping, without replacing their retained snapshots
  on failure. Validate successful new imports with zero errors. Mapping missing
  real-world polygons is content work, not permission to weaken implementation
  tests or a requirement that the implementer fabricate them autonomously.
- [ ] Lock a small global corpus in tooling/osm_import/testdata/global_cases.json:
  a US parkland course, US coastal course, continental European course, southern
  hemisphere course and sparse-mapping course, plus synthetic dateline/polar
  cases. Resolve and record source identities once; do not depend on name-search
  results in tests. Incomplete cases must fail honestly; completeness is not
  inferred from a course being famous.
- [ ] Record compressed/decoded course sizes and cold/warm timings for the corpus.
  No 2 m high-resolution fiction over a 30 m source. No need to install local
  GIS/OSM servers, download rasters manually, answer runtime prompts or inspect
  every successful course by playing it before a package can be built.
- [ ] Remove superseded aerial flags/config/keys, unused fields and imports,
  generated-fairway/circular-green fallback code and misleading audit wording.
  Keep only source adapters actually used. No speculative bridge renderer,
  multi-tee gameplay, synthetic green contours or lossy terrain optimization.
- [ ] Check links and paths, update the affected durable docs, then delete this
  active plan when implementation is complete.

## 16. Research sources and adoption decisions

Checked during the 2026-11-27 research; URLs and product capabilities must be
validated by adapter tests, not treated as permanent service guarantees.

| Source | Decision |
|---|---|
| [TGC Designer Tools](https://github.com/chadrockey/TGC-Designer-Tools) | Relevant precedent for OSM outlines plus lidar; not an independent worldwide geometry database or a dependency to copy wholesale |
| [GolfForge attribution](https://github.com/GolfForge/golfforge/blob/main/ATTRIBUTION.md) | Another OSM-based reconstruction; its displayed geometry is not independent confirmation of ours |
| [OpenYardage sources](https://openyardage.com/en/data-sources.html) | Useful source-discovery example; its course edges and derived measurements come from OSM |
| [Mapterhorn access](https://mapterhorn.com/data-access/) and [FAQ](https://mapterhorn.com/faq/) | Unified free terrain acquisition candidate; retain original licences and test fidelity |
| [Mapterhorn encoding](https://github.com/mapterhorn/mapterhorn/blob/main/pipelines/utils.py) and [source catalog](https://github.com/mapterhorn/mapterhorn/tree/main/source-catalog) | Inspect zoom-dependent precision, processing and source metadata; lossless image compression does not imply unmodified terrain |
| [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services) and [National Map API](https://apps.nationalmap.gov/tnmaccess/) | Detailed US bare-earth raster acquisition and control data; coverage varies |
| [GEDTM30 paper](https://pmc.ncbi.nlm.nih.gov/articles/PMC12296579/) | Coarse global bare-earth estimate, not measured green contours |
| [Meta/WRI canopy](https://registry.opendata.aws/dataforgood-fb-forests/) | Approved global estimated vegetation evidence; CC BY 4.0 data product, not local ML inference |
| [yardage-hub data](https://github.com/lukhed/yardage-hub-data) | Selected open US scorecard/provenance snapshot; coverage is partial |
| [OpenGolfAPI schema](https://github.com/opengolfapi/schema) and [terms](https://courses.opengolfapi.org/legal/terms) | Optional open structured references; inspect field origins and distinguish course directories/scorecards from polygon coverage |
| [OpenGC](https://www.opengc.net/) | Promising worldwide scorecard reference; not selected as an automatic dependency until a usable licensed schema/export is verified |
| [TeeTime.AI data](https://teetime.ai/data), [Clubhouse Collector](https://clubhousecollector.com/open-data/) | Primarily discovery/metadata; not replacements for detailed hole geometry or independent bunker inventories |
| [GolfAPI](https://golfapi.io/) and [GolfCore terms](https://www.golfcore.org/terms/) | Not selected: commercial/free access does not supply the required open redistribution rights |
| [Ariad model card](https://huggingface.co/ariadgolf/golf-course-segmentation) | Not selected: four-band imagery/model stack, OSM-based labels and no explicit model-weight licence; predictions cannot certify missing hazards |
| [USDA NAIP catalog](https://catalog.data.gov/dataset/national-agriculture-imagery-program-naip-imagery) | Public-domain contiguous-US imagery for a checker benchmark; no all-state/worldwide high-resolution claim |
| [PDOK RGB](https://www.pdok.nl/introductie/-/article/pdok-luchtfoto-rgb-open-), [infrared](https://www.pdok.nl/introductie/-/article/pdok-luchtfoto-infrarood-open-) | Open Dutch imagery via standard services; useful third-source generalization test |
| [France BD ORTHO](https://www.ign.fr/files/default/2026-01/IGN_fonds_plans_janvier2026.pdf), [Spain PNOA](https://pnoa.ign.es/) | Detailed national imagery candidates; lock actual dataset licence/access and OSM compatibility before acquisition |
| [South Africa NGI](https://ngi.dlrrd.gov.za/index.php/what-we-do/aerial-photography-and-imagery), [Bogota IDECA](https://ideca.gov.co/mapas/imagenes-de-sensores-remotos/ortoimagenes), [Sao Paulo GeoSampa](https://metadados.geosampa.prefeitura.sp.gov.br/geonetwork/srv/api/records/892c862e-f564-4b1c-a3d0-9d28052e5d58) | Concrete national/city high-resolution sources, not continent-wide coverage or blanket ML/OSM permission |
| [U-Net paper](https://arxiv.org/abs/1505.04597) | Shared segmentation architecture precedent; not a licensed pretrained golf detector or evidence of achieved warning accuracy |
| [OSM tee](https://wiki.openstreetmap.org/wiki/Tag:golf%3Dtee), [grass](https://wiki.openstreetmap.org/wiki/Tag:surface%3Dgrass), [artificial turf](https://wiki.openstreetmap.org/wiki/Tag:surface%3Dartificial_turf) | Preserve tee function and observed material separately; material alone does not establish platform construction |
| [OSM API policy](https://operations.osmfoundation.org/policies/api/), [Geofabrik](https://download.geofabrik.de/technical.html), [pyosmium](https://docs.osmcode.org/pyosmium/latest/user_manual/10-Replication-Tools/) | Read-only acquisition and batch snapshots without hosting |
| [OSMF attribution](https://osmfoundation.org/wiki/Licence/Attribution_Guidelines), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/legalcode) | Discoverable credits plus distributed data notices; attribution is not removed |

No researched source establishes complete free, independently surveyed polygons,
bunker counts or green sizes for every course worldwide. The implementation must
expose missing evidence rather than turn an OSM-derived database into a false
second opinion. Independent course guides, scorecards and inventories improve
checks where their provenance, layout, date and reuse rights support them.
