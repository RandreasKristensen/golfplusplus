# Drawing through SDL_GPU instead of OpenGL

For long-term support on macOS. The game runs on SDL3 but draws with
OpenGL 3.3 core. Apple's OpenGL is frozen at 4.1 and
translated onto Metal with no fixes since macOS 10.14; SDL_GPU draws through
Metal on macOS (10.14+, Apple Silicon or a recent Intel Mac), Vulkan on
Linux and Direct3D 12 or Vulkan on Windows. Read
[rendering rules](../rendering_rules.md), [content rules](../content_rules.md)
and [development procedures](../development.md) first.

What it is not: a speed-up. The GPU does the same shader work either way;
draw submission costs the CPU less, which only shows if the frame is CPU-bound
(measure first with `golfpp-picture-check` profile and
`tooling/picture_check/full_app_benchmark.py`). Ported carelessly it is
slower: pipelines must all be built at load, never during play.

## Decide first (owner)

- [ ] Whether and when: now that macOS still runs OpenGL, this can wait until
  Apple removes it or a macOS bug forces it.
- [ ] Shaders: one source language compiled to SPIR-V (Vulkan), MSL (Metal)
  and DXIL (Direct3D 12) at build time with SDL_shadercross, a new
  dependency to approve and licence; or hand-kept per backend (not
  recommended).
- [ ] Minimum hardware: SDL_GPU on Direct3D 12 needs feature level 11_1, on
  Vulkan 1.0 drivers; older machines that run OpenGL 3.3 today may not run
  it. Keep an OpenGL fallback (two renderers to maintain), or drop them?
- [ ] The Steam Deck runs Vulkan natively: check the launch todo's Deck notes
  still hold.

## Today

- Every GL call is in `src/renderer/` and `src/core/` (the executable only):
  `gl_loader.*` (the function table, AGENTS.md's one global), `shader.cpp`,
  `framebuffer.cpp`, `gl_storage.cpp`, the passes (`shadow_map_pass`,
  `lamp_shadow_pass`, `sun_shaft_pass`, `backdrop_pass`, `eyepiece_pass`, the
  camcorder, tape and TV in `renderer.cpp`) and each batch's renderer.
- 69 shader files in `assets/picture/shaders/` (`#version 330 core`, with
  `lighting.glsl` and other shared includes), loaded at run time.
- The pipeline `scene -> camcorder -> tape -> overlay -> TV` and its
  low-res scene targets are rendering rules, not GL details: they stay.
- The rendered checks (`tooling/picture_check/`, `golfpp-preview-prop`) read
  pixels back through GL.
- SDL_GPU has no line width. The flight line is already triangles
  (`renderer/flight_ribbon.h`, built on the CPU) and must stay as thick as
  today: port its draw as triangles, never as a line list. Its test checks
  the width in pixels through the camera.

## Parts

1. **A backend seam.** Name what the renderer asks of the GPU (buffers,
   textures, render targets, pipelines, draws, readback) behind one interface
   in `src/renderer/`, implemented first by today's GL, with no change in the
   picture. Every pass and batch moves onto it.
2. **Shaders built per backend** by the decided tool at build time, shipped
   compiled; uniforms become uniform buffers with explicit bindings; the
   shared includes kept.
3. **The SDL_GPU backend** behind the seam: one pass at a time, scene first,
   then camcorder, tape, overlay, TV; all pipelines built at course load.
4. **Readback** for screenshots and the rendered checks through SDL_GPU's
   download transfers.
5. **Remove GL** (or keep it as the decided fallback), `OpenGL::GL` from
   `CMakeLists.txt`, and the GL function table from AGENTS.md's exceptions.

## Done when

Windows, macOS and Linux release builds draw through SDL_GPU; the visual tour
(`GOLFPP_TOUR`) and every rendered check match before and after; frame times
are no worse at every preset.
