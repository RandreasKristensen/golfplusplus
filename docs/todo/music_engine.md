# Music engine: the owner's score, by weather and time of day

The owner is composing music for the game and wants it played by the
situation: which song fits the weather and the time of day, songs fading in,
out and into each other, the changes landing on musical and game moments
rather than at random. Read [rendering rules](../rendering_rules.md) (sound),
[content rules](../content_rules.md) and
[development procedures](../development.md) first. Builds after
`sdl3_port.md`, which sets the audio engine up for it.

## Orchestration

One Opus orchestrator owns this file. **Before anything is built, put every
question under "Decide first" to the owner** (one prompt, the recommended
option first) and write the answers into this file in place of the questions.
Then confirm each "today" below in the code, give the numbered parts to Sonnet
implementers (one writer at a time in its tree; read-only reviewers
alongside), review every diff against AGENTS.md and run the checks. When
built, record the outcomes in the docs named below and delete this file.

## Decide first (owner)

- [ ] **What picks a song.** Recommended: a cue table in data
  (`assets/sound/music.json`): each song lists the weather kinds
  (`src/game/weather.h`) and parts of the day (from `game_day_at`, the clock
  players see) it fits, and a weight. Plus menus and the hub as their own
  places? Night and storms their own songs?
- [ ] **How songs are built.** Whole songs only, or stems (layers such as
  drums, pads, melody, recorded to the same tempo and length) that come and go
  over one bed as the weather changes? Stems are what make "the rain comes in
  and the drums drop out" possible; they ask more of the composing.
- [ ] **When changes happen.** The weather or hour changing only queues a
  change; it lands at the next marked moment: a bar or phrase boundary the
  song's data lists, the song's end, or a game moment. Which game moments:
  stepping onto a tee, the ball dropping in the cup, sunrise and sunset,
  the first lightning, boarding the bus, entering and leaving the menus?
- [ ] **Silence.** Real golf is quiet. Does music play all the time, or in
  stretches with silence between songs (and how long)? Quieter or off while
  anyone in my group addresses or swings?
- [ ] **With the ambience and the radio.** Does the ambience stay under the
  music? When the cart radio (`cart_radio.md`) plays, does the score fade out
  and come back after?
- [ ] **Where it is heard.** In my head (unplaced, like the ambience today),
  or does the hub's music come from the terrace's speakers? Muffled under
  water like everything else?
- [ ] **Online.** Each player hears their own score from their own weather and
  clock (recommended: nothing replicated), or the group's songs kept in step?
- [ ] **Files.** OGG Vorbis (recommended: small, loops sample-accurately) or
  WAV for stems; MP3 only for the radio (its seeking is not exact). Loudness
  target the songs are mastered to?
- [ ] **Volume.** `music_volume` today scales the ambience: split it into
  music and ambience settings?

## Today

- `src/audio/audio_engine.h` plays sounds from `assets/sound/sounds.json`;
  the ambience is one streamed bed at a time (`start_ambience`), chosen in
  `src/core/app.cpp` and `app_hub.cpp`, under the `music_volume` setting.
- After the SDL3 port it plays on SDL3_mixer, which gives what this needs:
  any number of streamed tracks, fades in (`MIX_PROP_PLAY_FADE_IN_*`) and out
  (`MIX_StopTrack` in frames), loop points (`MIX_PROP_PLAY_LOOP_START_*`),
  sample-aligned starts of several tracks (`MIX_PlayTag`, or `MIX_LockMixer`
  around several `MIX_PlayTrack`), playback position in frames, and groups
  with their own post-mix (`MIX_CreateGroup`) for a music bus.
- Weather is `src/game/weather.h` (`course_weather_at` in `mode_dispatch.h`);
  the time of day a rule may read is `game_day_at` (`sky_clock.h` is visual
  only).
- No music ships today. The owner's songs are made by the owner: record that
  in `docs/content_rules.md`; flag any AI-generated audio (AGENTS.md).

## 1. The cue table and its loader

`assets/sound/music.json` as decided: songs, their files, stems, tempo and
marked moments (in frames or beats), loop region, what they fit, weights and
fade lengths. A loader in `src/audio/` that fails loudly on a missing file or
a moment past the song's end. **Tests:** a fixture table loads; every shipped
song's files exist; bad tables fail with a named error.

## 2. The director (pure)

SDL-free, in `src/audio/`: from the weather, the part of the day, the place,
the game moments of the frame and the current song's position, decide what
should play, what fades and when; a value out, no I/O. Changes wait for the
next marked moment; a change asked for during a fade replaces the queued one,
never stacks. Seeded choice among fitting songs, no repeat of the last one.
**Tests:** a weather change mid-phrase lands on the next boundary; rain in
the middle of a fade; the same inputs give the same plan.

## 3. Playing the plan

The audio engine carries out the director's plan: streams each song or stem
on its own track in a music group, starts stems together on one sample frame,
fades by the plan's lengths, keeps the next song opened ahead so changes land
on time, and fails soft (logged once, game runs on). Opening files never
blocks the frame (worker thread, as the radio). **Test:** a fake mixer
(`voice_pool.h`'s `mixer_channels` pattern) sees the plan's starts, stops and
fades at the planned frames.

## 4. The settings and the game moments

The volume setting(s) as decided (`settings.json`, `settings_menu.h`,
`en.json`); the game moments pushed from where they happen, as world sounds
are (`src/game/world_sounds.h`), never read from keys.

## Running in parallel with other todos

Builds after `sdl3_port.md` (`src/audio/`). Shared with `cart_radio.md`
(`src/audio/`, the music and radio volumes, the radio fading the score) and
`figure_cart_covers.md` (`settings.json`). No protocol or save changes unless online
music is decided.

## Checks

The test triad from AGENTS.md; in the real app, sit through a weather change
and a sunset on a course and hear the change land on a moment, with no gap
or click.
