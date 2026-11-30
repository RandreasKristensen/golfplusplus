# SDL3 port: what is left to verify

The game, its tools and the release tooling run on SDL3 3.4.20 and SDL3_mixer
3.2.4 (OpenGL 3.3 core kept; SDL_GPU is `sdl_gpu.md`). The Windows build,
tests, a release-like install and the picture before and after are checked
locally. Left, before deleting this file:

- [ ] A macOS and a Linux release from `.github/workflows/release.yml`: SDL3
  and SDL3_mixer build from `tooling/release/build_deps.sh` (the Linux apt
  list is new), the game links them statically, and each package starts.
- [ ] A Windows release from `build_release.ps1` on a PC without MSYS2: it links
  the same static SDL3 and SDL3_mixer and ships only the MinGW runtime DLLs.
- [ ] In the real app on each platform: mouse look and the wheel feel as
  before (SDL3 reports both as floats), fullscreen, name entry, and sound
  (ambience, placed sounds, underwater).
- [ ] The Steam Deck notes in `launch_todo.md` still hold.
