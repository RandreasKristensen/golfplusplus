# Cart radio: my own music from a folder

The owner wants a radio in the carts that plays songs from a folder on the
player's computer, shuffled (a mix) or in order, the folder chosen in
settings. Read [rendering rules](../rendering_rules.md) (sound, UI),
[content rules](../content_rules.md) and [development procedures](../development.md)
(dependencies) first; [networking rules](../networking_rules.md) if the owner
wants others to hear it.

## Orchestration

One Opus orchestrator owns this file. **Before anything is built, put every
question under "Decide first" to the owner** (one prompt, the recommended
option first) and write the answers into this file in place of the questions.
Then confirm each "today" below in the code, give the numbered parts to Sonnet
implementers (one writer at a time in its tree; read-only reviewers
alongside), review every diff against AGENTS.md and run the checks. Show the
owner a photographed preview of the radio model (`tooling/art/preview_prop/`)
before wiring it in. When built, record the outcomes in the docs named below
and delete this file.

## Decide first (owner)

- [ ] **Controls.** Today in a seat W/S drive, A/D steer, F gets out, the mouse
  looks, the wheel picks clubs and the right button frees the effect cursor
  (`docs/todo/cart_fixes.md` part 5). Free keys include Q, E, N, X, Z, V and
  3-9. Options:
  1. *(Recommended)* **Keys while seated:** E on/off, Q next song, hold Q to go
     back one, the wheel the radio's volume while seated (clubs cannot be
     changed in a seat anyway, confirm), Shift+E switches mix/in order. Shown
     on the help screen (`help.*`), and the radio's face shows the state.
  2. **Press its buttons in the world:** hold the right button (the effect
     cursor) and click the radio's buttons on the dash: play, next, back,
     mix, a volume knob. Most in keeping with "UI in the world", but slower.
  3. Both: keys for play/next, the buttons for everything.
- [ ] **Who may use it.** Driver only, or the passenger too?
- [ ] **What the radio is.** A dash radio, or something 1989: a cassette
  boombox strapped in the cart's basket? Drawn by code either way. Does it
  show the song (scrolling text on a small display), or only on/off lights?
- [ ] **Where it is heard.** From the cart's speaker in the world
  (`sound_placement.h`): it fades as I walk off to my ball and comes back
  when I return. Or "in my head" at full level only while seated. Does it
  keep playing while I am out of the cart, or stop when I get out?
- [ ] **What it sounds like.** Clean, or through a small tinny speaker
  (band-pass, a little crackle) to match the camcorder picture? Does the
  ambience stay underneath?
- [ ] **Online.** The songs are on my computer only, so other players cannot
  hear them. Options: *(recommended)* nobody else hears anything; or others
  near my cart hear a muffled stand-in "radio" sound (a replicated on/off flag
  on the cart row: a protocol bump). Does my passenger hear their own music,
  mine (impossible without sending audio), or nothing?
- [ ] **Etiquette.** Should it duck (go quiet) while anyone in my group
  addresses or swings? Real golf has no rule; it is courtesy. A mute would be
  an owner departure, named in data.
- [ ] **The folder setting.** Settings are whole numbers today; a folder is a
  path. Options: *(recommended)* a fixed `music` folder next to the settings
  file, the settings tile saying where it is and a button that opens it in
  Explorer/Finder; or a typed path; or a native folder picker (SDL3's
  `SDL_ShowOpenFolderDialog`, asynchronous, on Windows, macOS and Linux).
- [ ] **Which songs.** Subfolders too? In order means filename order (natural:
  `2` before `10`)? Does the mix avoid repeats until all have played? Resume
  the song and position next session, or start fresh?
- [ ] **Volume.** Its own setting, or under `music_volume`?
- [ ] **Formats.** MP3, OGG and WAV play today. FLAC means turning on
  SDL3_mixer's dr_flac decoder (`tooling/release/build_deps.sh`): a change to
  an approved dependency and one more licence to ship. Wanted?

## Today

- `src/audio/audio_engine.h` mixes many sounds at once on SDL3_mixer tracks
  (`voice_pool.h`). SDL3_mixer has no single music stream: the radio gets its
  own track beside the ambience, and songs stream from disk with
  `MIX_SetTrackIOStream` instead of loading whole into memory.
  `MIX_SetTrackGain` gives the fade with distance; a placed radio pans with
  `MIX_SetTrack3DPosition` like any placed sound, if the owner wants it
  placed.
- `src/game/settings.h`: settings are integers in a separate file beside the
  save; a folder path adds a string value there (no save version bump, since
  it is not the save).
- `src/core/key_bindings.cpp` is the one place keys are bound; game reads
  intents (`game_input`), never keys.

## 1. The player: songs from a folder

Pure, SDL-free, in `src/game/` or `src/audio/`: list a folder's playable
files (filesystem error codes, no exceptions), order them or shuffle with a
seed, next/back/end of list. A missing or empty folder is not an error: the
radio has nothing to play and says so on its face, never an error message.
**Tests:** order, natural sort, shuffle without repeats, empty and missing
folders, an unreadable file skipped.

## 2. The sound

The radio stream in the audio engine beside the ambience, at its volume
setting, louder and quieter with distance from the cart (owner: wanted),
through the speaker filter if decided. Fails soft like every sound (logged
once, game runs on).

Never blocks the frame: listing the folder and opening a song (which may
scan a whole MP3) run on a worker thread; the frame loop only picks up a
finished open and starts it with `MIX_PlayTrack`. The next song is opened
while the current one plays, so songs follow with no gap.
`MIX_SetTrackStoppedCallback` runs inside the mixer: it only sets an atomic
flag the frame loop reads, never calls SDL3_mixer. **Test:** a slow fake
loader never stalls the frame loop's update.

## 3. The radio and its controls

The radio model on the cart (`assets/play/items/cart/golf_cart.json` or its
prop), its state on its face, the decided controls as intents, the help text.
Its state is per player and local, kept in the settings file if it should
resume. Online sharing only if decided (protocol bump, regenerated bindings).
**Tests:** intents from keys; the controls only work in the decided seats;
the radio's face projects through the camera where the model puts it.

## 4. The setting

The folder setting as decided, in `assets/interface/settings.json` and
`settings_menu.h`, text in `en.json`. Document in `docs/content_rules.md` that
the game ships no music and plays only the player's own files.

## Running in parallel with other todos

Builds after `sdl3_port.md` (`src/audio/`). Can run in its own worktree if
the owner allows it (the owner creates and merges it). Shared with
`cart_fixes.md` (`golf_cart.json`, cart batch), `figure_cart_covers.md`
(`settings.json`), `music_engine.md` (`src/audio/`, the score fading for the
radio, the music volume), and
`protocol_version` only if online is decided: bump last after updating from
`main`.

## Checks

The test triad from AGENTS.md; play a folder of MP3 and OGG files in the real
app; the online check against a fresh local database only if the cart row
changed.
