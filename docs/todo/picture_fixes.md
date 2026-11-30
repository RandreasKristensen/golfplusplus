# Picture fixes: greens at night, the flagstick's shadow, pond edges, names in the zoom, others' beer

From the owner's bug list (`docs/ideas.md`, 2026-11-30). Read
[rendering rules](../rendering_rules.md) first. Each part is a separate,
independent fix.

## Orchestration

One Opus orchestrator owns this file. For each part a Sonnet implementer first
finds the cause (reporting it before changing anything), then fixes it; one
writer at a time in its tree, read-only reviewers alongside. The orchestrator
reviews every diff against AGENTS.md and runs the checks. Look at the result
in the picture (the F2 panel, the visual tour `GOLFPP_TOUR`, the rendered
checks in `tooling/picture_check/`), not just in tests. When built, delete
this file.

## Running in parallel with other todos

This todo can run in its own worktree beside the others if the owner allows
worktrees for the run (AGENTS.md otherwise keeps every agent on `main` with no
branches). The owner creates and merges it; the orchestrator does not commit,
branch or merge.

- Owns: `assets/picture/shaders/` (terrain, water, eyepiece), `water_batch.*`,
  `water_renderer.*`, `shadow_map_pass.*`, `shadow_casters.*`,
  `online_overlay.*`, `eyepiece_pass.*`, held-item drawing for others.
- Shared: `assets/picture/lighting.json` (`figure_cart_covers.md` may touch its
  `figures`), `src/core/render_online.cpp` and `src/renderer/render_data.h`.
  No protocol or save changes.

## 1. Greens blind at night

**Today:** greens are always far too bright at night, practically blinding.
**Wanted:** under the same light a green is no brighter than the fairway
beside it (a little darker, as close-mown turf is). Suspects: the green's turf
in `terrain.frag`, floodlight or moonlight response, the night keys in
`lighting.json`. Fix the cause, not a night-only green dimmer. Test on the CPU
lighting path where one exists.

## 2. The flagstick has no shadow

**Today:** the pole in the hole casts no shadow, or only at some distance from
it. **Wanted:** it casts at every distance its shadow is visible. Suspects: the
pole thinner than a shadow-map texel, its caster culled or not uploaded at
some distances (`shadow_map_pass.h`, the world markers' uploads,
`caster_index.h`). Test the caster selection across distances.

## 3. Black triangles at pond edges

**Today:** every pond's edge shows black triangles; it always looks broken.
**Wanted:** a clean edge where water meets the bank. Suspects: the pond pieces
ending on the rounded outline (`water_batch.h`), absorption at zero depth, the
scene copy or mirror missing at the edge, depth fighting with the bank. Add a
rendered check in `tooling/picture_check/` that finds them.

## 4. Names over heads in the rangefinder's zoom

**Today:** the name tags over other players are wrong when seen in the
rangefinder's zoom. `draw_name_tags` projects with the main view, while the
eyepiece shows a zoomed view. **Wanted:** inside the eyepiece a name sits over
the zoomed figure (projected through the eyepiece's camera, clipped to its
disc); outside it, as now. A placement test projects through both cameras and
asserts screen position.

## 5. Other players' beer is the wrong way round

Moved to [hud_cleanup.md](hud_cleanup.md) part 6, which fixes its cause: the
figure keeps its own copy of the grip.

## Checks

The test triad from AGENTS.md and the rendered checks touched; screenshots
before and after for each part in the final report.
