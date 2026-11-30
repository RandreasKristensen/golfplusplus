# Courses as server data

Move courses out of the SpacetimeDB module into immutable per-course packages
held in tables, so the module's size no longer depends on the number of
courses. Preserve the current game's course-building and rendering behavior.
[Global course imports](global_course_pipeline.md) writes the package format
defined here; this plan does not depend on that importer work.

Implement the checklists in dependency order. Measurement tasks have
acceptance rules; a failed rule is an implementation failure to resolve, not
permission to relax the requirement.

## 1. Fixed scope and owner decisions

- [ ] Ordinary content updates use course_revision_drain: existing bookings and
  players keep their course revision; new bookings use the replacement. Retire
  the draining world when its users, bookings and simulation no longer need it.
  This explicitly replaces the one-world-per-course restriction during a drain;
  retain one shared uncapped world per course revision, not one per group.
- [ ] Core simulation and protocol changes still deploy together, as required
  by the project's alpha rules. Course revision draining is not mixed-version
  physics, a protocol compatibility shim, or a rolling module deployment.

## 2. Implementation map and baseline

Read the header purpose comments before editing the associated systems. Follow
[content rules](../content_rules.md), [gameplay rules](../gameplay_rules.md),
[networking rules](../networking_rules.md) and
[development procedures](../development.md).

| Work | Existing entry points |
|---|---|
| Course parsing and assembly | src/game/course_loader.*, course_world_loader.*, hole_loader.*, course_session.*, play_area.* |
| Server content and cache | server/golfpp_module/src/server_content.*, module_cache.*, lib.cpp |
| Embedding | server/golfpp_module/CMakeLists.txt, embed_content.cmake |
| Compatibility and transfer | src/game/content_hash.*, src/net/net_client.*, stdb_bridge.h, net/client_bridge/src/ |
| Travel and course selection | src/core/online_session.*, tee_book.*, src/game/net_types.h, server tee/play reducers |
| Distribution | tooling/release/, tooling/net/dev.ps1, server/README.md, server/hosting.md |

- [ ] Use the current storage measurements as a baseline, not a future limit:
  303 files, 92,679,424 bytes; course JSON 59,646,112 bytes; BMPs 33,033,312 bytes.
  Combined gzip of course JSON measured 13,234,760 bytes. The existing local
  lib.wasm measured 16,483,202 bytes and content.gz 13,298,790 bytes. Built files
  may be stale: record fresh build measurements during implementation.
- [ ] Preserve the earlier deployment evidence: on 2026-11-24 Maincloud rejected
  a 63 MB module with HTTP 413 while an earlier roughly 35 MB module published;
  the local server accepted 63 MB. These observations do not establish a stable
  documented upload limit. The plan removes course-count growth from the module
  instead of depending on a larger upload allowance.
- [ ] Reproduce the documented cold large-course cost from
  [performance.md](../performance.md). The earlier measurement was about 3.3 s
  of extra module time at course entry. Do not treat a warm module cache as a
  guarantee of reducer performance or correctness.

## 3. Canonical packages and lossless conversion

- [ ] First convert existing shipped assets into per-course packages losslessly.
  Preserve their geometry and loaded numeric values, without fetching new
  sources. Record these as retained snapshots in tooling. This does not certify
  them under the strict importer. Failed strict reimports leave those snapshots
  playable and produce mapping work; inventing OSM polygons to make all 18 pass
  is not part of implementation completion.
- [ ] Audit all existing shipped courses for branded names/IDs under the
  neutral-name policy in [global course imports](global_course_pipeline.md) and
  update references consistently during the conversion. Do not silently retain
  branded existing assets under the baseline-preservation exception. Preserve
  loaded geometry/settings while renaming identities consistently.
- [ ] Migrate current per-course settings into
  assets/world/courses/<safe_id>/profile.json without changing their loaded
  values. Move current species choices to profile assignments rather than
  inferring them again. Seed new profiles from the existing authored defaults;
  mark them as defaults, not observed local conditions.
- [ ] Use a shared C++ package decoder for game, native check tools and WASM.
  Keep source JSON convenient for authoring; runtime imported courses use the
  package, not a second compatibility loader for the superseded course format.
  Keep scripted-hub authoring through its established generator.
- [ ] Define format 1 with fixed magic/version, explicit little-endian lengths,
  sorted section directory, codec and decoded length per section, and SHA-256
  checksums. Sections are manifest, physical geometry, terrain blocks,
  vegetation, authored profile and attribution. Exclude raw GIS, source images,
  reports, usernames, credentials and acquisition timestamps.
- [ ] Sort physical features by stable ID and arrays by documented order.
  Canonicalize JSON metadata. Serialize binary32 fields by their exact loaded
  bits in the unchanged conversion. Encode terrain's existing integer-centimetre
  row deltas as signed zigzag varints; preserve the current float conversion
  operation. Overflow uses a checked wider representation, never wrapping.
- [ ] Compress independent blocks with zlib. Use 4 MiB maximum decoded blocks,
  512 MiB maximum total decoded package data and checked counts/products before
  allocation. Reject unknown codecs, overlaps, non-finite numbers, truncation,
  malformed varints and decompression beyond declared limits.
- [ ] Identify a package by SHA-256 of its exact complete bytes. Keep separate
  geometry, profile and simulation-dependency digests in the manifest. The
  authoring profile remains separate even though both are delivered together.
  Cryptographic digests verify bytes; authorization still comes from the server.
- [ ] Keep current terrain precision and explicit tree instances. Do not promise
  large size reductions from binary encoding alone: compare with current gzip,
  and report compressed bytes, decode time and loaded memory separately.
- [ ] Prove exact loaded-value equality and unchanged native/WASM shot, roll,
  walking and cart outcomes for the lossless package conversion. New source
  imports may deliberately change geometry, but cannot pass as lossless changes.

## 4. SpacetimeDB content tables and deployment

- [ ] Keep only core simulation content and the scripted hub embedded. Course
  catalog entries, profiles, terrain and geometry come from tables. Adding
  courses must not increase the module's embedded-data section or require a
  module rebuild. Remove all-course inflation from module_cache.
- [ ] Use private indexed storage for staged payloads. Define immutable course
  revisions, a chunk table keyed by revision/section/index, a validated manifest
  and a small public catalog. Initial payload chunk size is 64 KiB. Confirm it
  on the installed host with actual BSATN upload and subscription tests; reduce
  it deterministically to the largest passing power of two if the transport
  rejects it. Do not invent a documented row/message limit.
- [ ] Build an uploader using the existing Rust SDK, not shell-built huge JSON
  arguments. Authenticate every upload/seal/activation/cleanup operation as
  owner. Check indices, total size, per-chunk hash, expected manifest and codec.
  Equal repeated chunks succeed; differing bytes for an existing key fail.
- [ ] Stage uploads without affecting the live catalog. Validate bounded pieces,
  decoded content and whole-package digests before sealing. A short transaction
  activates only a complete sealed revision. Do not assume one unbounded reducer
  can upload, decompress, build and activate every course at once.
- [ ] Test interrupted/resumed upload, failure during seal, duplicate and missing
  chunks, incompatible core dependencies, unauthorized callers and stale deploy
  intents. A failed operation leaves the active revision unchanged. Garbage
  collection uses bounded indexed batches and retains anything referenced by a
  catalog, booking, world, flight or deploy operation.
- [ ] Use separate protocol/core compatibility and course-revision compatibility.
  Preserve the existing protocol handshake; core mismatch still refuses online
  play. Exclude courses from the core content fingerprint, and verify the exact
  course package and profile before course-world admission. An unrelated course
  update must not disconnect a player from a different course.
- [ ] Add scoped catalog and requested-revision transfer views. Clients fetch
  only missing chunks, verify the whole package, install atomically in their
  disk cache and unsubscribe from completed payload transfer. Never subscribe
  every client to the course blob table or attach blobs to frequent room views.
- [ ] Prefetch the booked course through the app/network layer, not game or
  renderer code. Admission requires the pinned package; failures are actionable
  download/integrity errors. Preserve complete snapshot adoption on travel and
  reconnect. No partial world becomes visible while data is arriving.

## 5. Course revision draining and maintenance

This is the named owner departure course_revision_drain. Parallel revisions are
allowed only for replacing content under the same core simulation version.

- [ ] Separate logical course ID, immutable package revision and world ID.
  Allocate stable nonreused world IDs for revisions. Every room-scoped row,
  view, command, motion, flight, flag, ball, body and cache lookup uses the
  resolved world, not an assumed world_id = 1. Keep group ID separate.
- [ ] A reservation pins a revision when booked. Key tee-time groups by course
  revision and departure instant; all seats in a group use the same world.
  Existing reservations retain their revision, including future reservations.
  Booking after activation selects only the current revision; changing an
  existing booking is a replacement under the normal booking rules.
- [ ] At activation mark the prior world draining and make the new revision the
  destination for new bookings in one transaction. Existing players continue
  unchanged. No ball, tee, cup or solid moves under them. Never mix revisions
  in one group or world. UI shows the player's own existing booking normally;
  revision IDs and real-world timestamps remain implementation details.
- [ ] Permit at most one current and one draining revision per logical course.
  A further validated update remains pending until the older world retires;
  process the latest pending revision next. This is bounded live-world state,
  not indefinite chains of simultaneous revisions. Never evict data referenced
  by an existing reservation just because no player is currently in that world.
- [ ] Retire a draining world only when it has no members, retained reservations
  or active flight/movement work. Cancel scheduled callbacks and remove its
  transient world rows transactionally/in bounded cleanup steps with a retired
  tombstone. Late commands/events cannot recreate it. Retain completed account
  progress and scores under their existing rules; never reinterpret an old
  in-flight record against the replacement ground.
- [ ] Persistent members may keep a draining revision alive indefinitely. Do
  not auto-kick them for a timeout. An explicit deployment --maintenance mode
  is the owner's allowed fallback: close admissions, settle/finish due work
  safely, return affected players to the hub, preserve completed-hole results,
  abandon unfinished holes under existing disconnect/return semantics, clear
  transient state and activate consistently. Never fabricate completed scores.
- [ ] Core/protocol updates use controlled maintenance and matching releases,
  not course_revision_drain. No old-physics emulation, protocol shim, save
  migration or simultaneous code versions. Keep alpha version bumps and
  regenerated Rust bindings/C bridge changes synchronized.
- [ ] Scope in-course visibility and collision to the revision's world. Social
  membership, booking counts, departure boards and catalog updates must not
  accidentally join players from different revisions. Test identical tee times
  on both worlds, group seats, disconnect/reconnect and returning to the hub.

## 6. Server loading, cold execution and memory

- [ ] Pass a server-owned content reader into content loading without adding
  SpacetimeDB includes to game/physics. Decode only the requested revision.
  Cache only immutable validated revisions, keyed by revision and core/build
  fingerprint. Never cache unsealed upload data or trust cache persistence for
  correctness. A rolled-back transaction cannot leave an authoritative live
  catalog entry in module-global state.
- [ ] Bound the parsed/built-course cache by accounted bytes; initial budget is
  512 MiB in network/server data. Evict least-recently-used unborrowed entries.
  A reducer keeps its selected course alive for that invocation. Persist source
  data in tables so every cache miss/restart is correct. Do not retain every
  course merely because it was visited. Exceeding a single-course safety budget
  is a reported capacity failure, never partial geometry or density truncation.
- [ ] Measure table read, decode and build costs separately on fresh and warm
  instances, while another course is active. Require no warm movement/shot
  regression above 10% median or 25% p95 versus the same-host baseline, and no
  cold entry regression above the baseline's p95. Run at least 30 samples per
  relevant path; exclude network acquisition from module execution timings.
- [ ] If decoded source packages fail that cold gate, move deterministic static
  build output and acceleration data into additional sealed package sections
  prepared by the shared native compiler. Compare exact positions, normals,
  materials, indices and simulation outcomes against the existing builder on
  native and WASM. The derived data includes the core/build fingerprint and is
  rejected when tuning/build dependencies differ. No independent collision
  mesh generator or unverified warmup-only solution.
- [ ] Before relying on tables at scale, seed a local database and Maincloud
  with a synthetic corpus of 1000 courses at today's per-course package size.
  Record resident database memory, Maincloud storage cost, restart/snapshot
  reload time and catalog query time. If any is unacceptable, store only the
  server's simulation sections (ground, solids, holes, vegetation collision) in
  tables and leave render-only sections to the client package.
- [ ] Keep optimizing the failing path until the gates pass; do not change
  gameplay tolerances or presume a SpacetimeDB upgrade solves it. Test the
  pinned CLI/C++/Rust versions together. Newer tiered table storage is not
  assumed available on the current 2.10.2 stack, and database paging does not
  bound the C++ decoded heap.

## 7. Dependencies and distribution

- [ ] Owner-approved addition: PicoSHA2 for shared native/WASM package
  verification. Reuse zlib. No new compression codec. Vendor PicoSHA2 at commit
  161cb3fc4170fa7a3eca9e582cebd27cc4d1fe29, subject to its known-vector and
  cross-platform tests. Include the upstream MIT notice through third_party.py.
  Use Python hashlib in tooling. Do not write another cryptographic hash
  implementation or use FNV as an authenticity claim.
- [ ] Ship installed course packages with client/offline and self-host releases.
  Include the uploader and package files in the server distribution. Local
  dev/release scripts seed tables automatically after module publication;
  unchanged packages are skipped. No GIS service, external account or upstream
  availability is needed to play an installed course offline or seed a local
  server from the release archive.
- [ ] Every release holds every course; the server download only covers
  courses added or changed since that release.
- [ ] Keep built packages out of git. Git holds each course's source, locks,
  profile and review files; packages go to release storage, addressed by
  their SHA-256. Build, test and release scripts fetch the pinned packages by
  hash and verify them, so a checkout needs no raster caches or reimport to
  build and test. Remove the generated course files from the repo when the
  packages replace them.
- [ ] Update networking rules and AGENTS.md's one-world wording when the
  corresponding implementation lands. Keep only the durable policy there; put
  format details with code. Update code_map, server/README.md,
  server/hosting.md, release scripts and the launch checklist without
  duplicating this plan.

## 8. Verification

- [ ] Package/table tests cover byte equality, malformed counts, hash failures,
  decompression bounds, interrupted upload, restart, eviction, failed activation,
  stale caches and scoped download. Reject a changed profile as well as changed
  geometry before a client enters the wrong course world.
- [ ] Online integration covers new booking on a replacement revision, existing
  booking on the draining revision, concurrent same-time groups, delayed next
  update, retirement, scheduled-event cleanup, core maintenance and offline
  play with the network disabled. Use disposable local databases.
- [ ] Run existing native tests and native/WASM determinism checks.
  Cross-platform release checks are required for the shared codec.

## 9. Delivery sequence and completion gates

Each phase changes the alpha client, server, content and bindings together as
needed. Temporary implementation steps are not permanent compatibility shims.

| Order | Deliverable | Required completion gate |
|---|---|---|
| 1 | Package codec, profile separation, table upload/download | Existing loaded values and deterministic gameplay unchanged; module size independent of course count |
| 2 | Revision-scoped worlds and booking/deploy lifecycle | Both revisions consistent; no mixed group, live terrain replacement or orphaned scheduled work |
| 3 | Release integration and cleanup | Offline/self-host release works; all tests pass; all-course embedding removed |

Done when the module's size no longer depends on the number of courses, a new
course reaches a running server without republishing the module, and the online
check (`tooling/net/online_check/`) plays a round on an uploaded course. Then
check links and paths, update the affected durable docs and delete this plan.

## 10. Research sources

| Source | Decision |
|---|---|
| [SpacetimeDB reducers](https://spacetimedb.com/docs/functions/reducers/) and [limits](https://spacetimedb.com/limits) | No reducer network/filesystem dependency; globals are not guaranteed persistent; measure actual host limits |
| [PicoSHA2](https://github.com/okdshin/PicoSHA2) | Approved portable SHA-256 implementation, MIT; pinned and tested |
