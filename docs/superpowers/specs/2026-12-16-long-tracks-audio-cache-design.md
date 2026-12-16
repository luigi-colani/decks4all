# Long tracks: windowed decoding and the Audio cache settings

Status: design, agreed in conversation on 2026-12-16. Base: fork `main`
(upstream decks4all 1.5.5, `0ecc9f7`), to be rebased onto upstream 1.5.6 once
its missing sources are committed upstream.

## Why

DJ mixes of two hours and more (for example a 128:37 min, 117 MB MP3) are
unusable on the Anbernic R36 Ultra (973 MB RAM, no swap):

- A deck decodes the whole track into RAM as 16-bit stereo PCM
  (`src/track.c` loader, 64k-frame chunks behind `Track.chunk[]`), about
  10 MB per minute. `MAX_CHUNKS 2048` caps a track at 2^27 frames = 50:43.5
  at 44.1 kHz; the loader stops there silently and the track ends there.
- Those 50 minutes alone take ~545 MB. Together with decks4all's base use
  (~89 MB on the device) and the background library analysis, the process
  is killed by the kernel's OOM killer after 7 to 10 minutes of playing.
- Long tracks are never cached: the analysis stores more waveform columns
  than `cache_load_raw()` accepts (`h.wave_cols <= MAX_WAVE_COLS`,
  `MAX_WAVE_COLS` = 50 min), so every start re-analyses every long track in
  the background, which adds memory peaks during play.

The user plays long mixes like normal tracks: **jumping, cueing and
looping** in them. Scratching was not named as a requirement.

## Goals

- Play tracks up to about 4 hours on the R36 Ultra, on either or both decks,
  without running out of memory and without cutting the track off.
- Cue point, hot cue, loop and slip jumps are instant (no gap), exactly as
  with fully decoded tracks.
- **No gaps in playback, ever** (user requirement). Jumps to positions that
  are not decoded use a *late join* (section 5) or, where enabled, the
  *low-res backup audio* (section 13); decoded audio streams to the output as
  soon as it exists, not chunk-at-a-time.
- Files too large to hold in RAM (long WAV, FLAC, ALAC) play from the SD card
  ("disc play"), are marked in the file browser, and stay gap-free.
- Audio decoded after a seek is sample-aligned exactly with audio decoded
  linearly and differs from it by less than -90 dBFS, so beat grids, sync,
  loops and the PLL stay exact and joins are inaudible.
- The user controls the memory trade-off in a new **Settings > Audio cache**
  sub-menu, bounded by the device's actual free memory.
- Long tracks are analysed once and cached like any other track.

## Non-goals

- Stems for windowed (long) tracks. A windowed track plays without stems;
  tracks that fit the window keep full stem support as today.
- Changing anything for tracks that fit inside the decoding window: they are
  still decoded completely, as today.
- Desktop/Android-specific tuning. The code stays portable; it is only tested
  on the R36 Ultra.

## Anti-goals (failure even if it "works")

- The audio callback ever blocks, waits on a lock, or touches the file
  system or the decoder.
- Clicks or sample offsets at chunk boundaries or after a seek (differences
  below -90 dBFS between seek-decoded and linearly decoded audio are
  accepted; position offsets are not).
- Any gap in playback: after a jump, after a load, on an SD card stall, or
  because the memory guard trimmed something.
- The library's background analysis delaying audio after a jump.
- The device running out of memory because of decks4all settings.

## Approaches considered

- **A. Decode window plus pre-decoded jump points, compressed file in RAM
  (chosen).** Only a window around the playhead and around every jump target
  is decoded; refills decode from a RAM copy of the compressed file (files too large for
  RAM: from the SD card, see section 14). Jumps to pre-decoded points are
  instant, everything else joins late by a few ms or uses low-res backup
  audio. No
  SD wear, no SD latency in the refill path.
- B. Decode once into a PCM file on the SD card and `mmap` it. Smallest engine
  change, exact seeks for free, but writes ~10 MB/min to the card (1.3 GB for
  the test mix, minutes of load time) and a page fault can stall the audio
  thread on SD latency, which risks dropouts. The kernel, not the app, decides
  what stays resident, so jump points cannot be guaranteed.
- C. Approach A reading the compressed file from the SD card. Saves the RAM
  copy, but refills then compete with the library worker and the other deck
  for SD bandwidth, making jump latency unpredictable.

The user picked A. C is used only for files that do not fit in RAM (long
lossless/WAV files, "disc play", section 14), as the user decided after the
design review.

## Design

### 1. Two kinds of tracks, one rule

The **decoding window** setting (below) is each deck's PCM budget. A track
whose whole decoded audio fits inside the window is decoded completely, as
today ("full" track). A longer track is a **windowed** track. There is no
separate threshold.

*(Designer's call)* A track's mode is decided **once, at load**, and never
changes while it is loaded. Lowering the window or a memory-guard trim only
affects windowed tracks; a loaded full track is never trimmed or converted.
Tracks with stems are exempt from the window rule: they keep today's full
decoding, bounded by the existing stem memory checks (`STEM_MEM_MAX_MB`,
`pcm_budget`); if a long track's stems do not fit, the plain track plays
windowed, as today it plays the plain track.

`MAX_CHUNKS` grows to cover about 4 hours (e.g. 10000 chunks: 4:07:40 at
44.1 kHz; only the pointer table grows, ~80 KB per track). Longer tracks are
refused with a message. `MAX_WAVE_COLS` follows the same length.

### 2. Track length versus decoded audio

Today `frames_ready` means both "decoded so far" and, implicitly, "length";
UI, grid editor (`editor.c`) and `track_sample()` rely on it. Split this:

- `length_frames`: the track's length, known from the decoder or the cache;
  used by the UI, overview, editor and end-of-track logic.
- Per chunk, an atomically published **valid range** `[lo, hi)` in frames.
  `hi` advances block by block while the decoder fills the chunk, so the
  engine can play the first decoded block of a chunk at once.
- For full tracks the behaviour is unchanged: chunks fill from 0 upward and
  `frames_ready` keeps working as today.

All PCM readers (`track_sample()`, the engine's direct chunk reads in
`engine.c` render/interpolation paths, `stems.c`, the editor's drift check)
read through one inline accessor that checks the chunk's valid range. A
frame outside it reads as silence, as frames past `frames_ready` do today.

### 3. Residency: window and pre-decoded jump points

For a windowed track, a per-deck **cache manager** (on the deck's decode
thread, never on the audio thread) keeps these regions decoded:

- **Playhead window:** the configured window length, one third behind the
  playhead and two thirds ahead (looping and slip mostly need what is ahead,
  reverse play and jog what is behind).
- **Jump points** (the user asked for *all* cue and jump points): ± the
  configured pre-decode time around the cue point, each of the 8 hot cues and
  their loop ends (`CueBank.end[]`), each of the up to 10 memory cues and
  their loop out-points (`CueBank.memory[]`, `out[]`, called via `cue_call`),
  and the active loop (the whole loop when it fits inside the window budget,
  otherwise ± pre-decode at its start and end).
- **Slip position** *(designer's call)*: ± the pre-decode time around the
  slip shadow position, moving along with it while the deck loops or jumps;
  not a second full window.

Chunks outside all regions are freed, furthest from the playhead first.
Regions are re-evaluated whenever the playhead moves into a different chunk
or a cue/hot cue/loop/slip point is set, moved or cleared.

### 4. Decoding from RAM and exact seeking

- On load, a windowed track's compressed file is read into RAM once if it
  fits the file budget; refills decode from that copy (no SD access after
  load). Larger files are disc play (section 14).
- `decoder_seek(Decoder*, int64_t out_frame)` is added behind the existing
  `decoder_open()` / `decoder_read()` interface, for all formats:
  - MP3: dr_mp3 seek table (`drmp3_calculate_seek_points` /
    `drmp3_bind_seek_table`), handling encoder delay and the bit reservoir
    via the seek points' frames-to-discard.
  - FLAC: `drflac_seek_to_pcm_frame`. WAV: `drwav_seek_to_pcm_frame`.
  - M4A: sample table lookup; AAC with one access unit of pre-roll, ALAC
    frames are independent.
- The resampler (cubic, used when the file rate differs from the output
  rate) computes its input position from the absolute output frame index
  instead of an accumulated float, and seeks with enough input pre-roll for
  its history, so seek and linear decoding are sample-aligned.
- **Pre-roll per format:** each seek starts early enough before the target,
  and the excess is decoded and discarded, that the output has converged
  (MP3: bit reservoir and encoder delay; AAC: one access unit; HE-AAC /
  HE-AACv2: enough access units for SBR/PS state to converge; ALAC, FLAC,
  WAV: none). Discarded pre-roll costs decode time only, not playback time.
- **Joins:** where a region decoded after a seek meets an already decoded
  region, the two are crossfaded over a few ms instead of switched.
- Seek tables are built during the analysis pass and stored in the analysis
  cache (bump `CACHE_VER`, or store them in a separate `<hash>.seek` file if
  that avoids re-analysing every library; builder's call, see below).
- **Test (gates the feature):** for each format and for resampled input,
  decode every chunk of a test file via `decoder_seek` and compare it with a
  linear decode. Pass: identical sample positions, and after the format's
  pre-roll a difference below -90 dBFS.
- **Fallback for slow convergence (user's idea):** if a format needs so much
  pre-roll that jumps would be audibly late, its long tracks automatically
  get low-res backup audio (section 13), regardless of the menu setting. It
  covers the convergence period after a seek and crossfades to full quality
  once the decoder has converged.
- Only a format that cannot be sample-aligned at all is not windowed: its
  long tracks load as full tracks up to what fits, as today, with a message
  that the track is cut. A per-format capability record holds pre-roll,
  fallback and windowable status.

### 5. Gap-free jumps: late join and streaming

When a jump targets a frame that is not decoded (outside all pre-decoded
regions) and no low-res backup audio is loaded for the track:

- the deck raises an **urgent refill** request for the target and **keeps
  playing the old position**;
- the decode thread seeks to the target and publishes each decoded block
  immediately (valid range `hi` moves forward per block), without waiting
  for the chunk;
- as soon as the first block is valid, the deck crossfades (a few ms) from
  the old position to **target + the time elapsed since the jump request**,
  as if the jump had happened on time. Beat phase, sync and quantised jumps
  stay correct; the first milliseconds at the target are skipped;
- the window then fills outward from the new position.

Expected lateness: about one audio block (~12 ms) for tracks held in RAM;
for disc play the measured SD seek time on top (section 14).

Other gap sources, closed by rule:

- **Play after load:** a deck accepts PLAY only once its cue region is
  decoded (a fraction of a second after load); the button press is kept and
  executed then.
- **Memory guard:** never trims jump points of a playing deck; it trims the
  playhead window (ahead part last) first.
- **Running out of window:** decoding is ~38x real time on the R36, so the
  window cannot be outrun; an SD stall longer than the window ahead is
  covered by the low-res backup audio when enabled, otherwise by keeping
  the window ahead large enough (the minimum window guarantees > 1 min).

### 6. Pausing background analysis

While an urgent refill is pending, the library worker pauses: it already
checks a counter (`g_loaders`) between decode blocks and yields to loading
decks; the urgent-refill flag is added to the same check, so the worker stops
within one decode block (~10 ms). It resumes once the deck has a few seconds
decoded at the new position. The deck's decode thread runs at a higher
priority than the library worker (both are lowered threads today).

The analysis itself is unchanged; the cache fix (section 8) means long
tracks are only analysed once.

### 7. Settings > Audio cache

A new settings sub-menu, following the pattern of *Gain & loudness* (rows,
then live status underneath):

```
AUDIO CACHE
  Jump point pre-decode      ± 5 s
  Decoding window            15:00
  Low-res backup audio       Disc play only
  ───────────────────────────────────────────────────────────
  Two decks need up to  462 MB   (free: 690 MB)
    window      2 × 159 MB
    jump points 2 ×  17 MB   (cue, hot cues, memory cues, loop, slip)
    files       2 ×  15 MB   (long tracks held in RAM)
    low-res     2 ×  40 MB   (2 h reference)
  Largest window this device allows: 21:45
  ───────────────────────────────────────────────────────────
  SD card     read 38 MB/s · seek 2.1 ms typ, 46 ms worst
  Jump to an uncached point
    long tracks in RAM     ~12 ms late (late join)
    disc play              ~15 ms typ, ~60 ms worst (late join)
    with low-res audio     on time (low-res, then full quality)
```

- **Low-res backup audio:** *Off*, *Disc play only* (default), *All long
  tracks*. Applies at the next track load. Its memory is part of the memory
  line and of the largest-window calculation.
- **SD card and jump-delay rows:** see section 14. They read "measuring…"
  until the test has run.

- **Jump point pre-decode:** one value applied before and after each jump
  point. 1 to 30 s in 1 s steps, default 5 s.
- **Decoding window:** adjusted in **15 s steps**, from 2:00 up to the largest
  window the device allows; default 15:00. Hold to repeat like other numeric
  settings.
- **Memory line:** the worst case for two loaded decks. Jump points are
  counted from the points actually set on the loaded tracks (each costs about
  0.35 MB per second of pre-decode; up to ~40 points per track), and from a
  typical 10 points per deck when nothing is loaded. Files use the actual
  loaded tracks' compressed sizes; with no long track loaded, a 2-hour
  320 kbps reference.
- **Largest allowed window:** computed from currently available memory
  (`MemAvailable` on Linux) plus the PCM decks4all already holds, minus a
  reserve for the library analysis and the system (~160 MB, builder to
  confirm by measurement on the device), minus jump points and files for two
  decks. The setting cannot be raised above it.
- Both values are saved in `settings.conf`. Changes apply immediately: a
  smaller window frees chunks at once, a larger one fills in the background.

### 8. Memory guard and automatic trimming

When a load (or a settings change, or the other deck's load) would exceed the
memory available, the windows of the loaded windowed tracks are **trimmed**
until everything fits, instead of refusing the load. The user is told with a
non-blocking overlay message shown for 5 seconds (the existing `ui_toast`
shows 1.6 s; a duration variant is needed), e.g.
"Audio cache trimmed to 9:15 per deck (low memory)". The configured value is
kept and restored when memory allows. Jump points are trimmed last. A load is
only refused if even the minimum window plus the compressed file cannot fit.

### 9. Cache fix for long tracks

`cache_save` stores at most `MAX_WAVE_COLS` waveform columns (with the new,
longer `MAX_WAVE_COLS`), so long tracks are cached and not re-analysed on
every start. Cache files from older versions with too many columns are
accepted and truncated on load instead of rejected.

### 10. First load of an uncached long track

The analysis needs one linear pass over the whole track. For a windowed track
loaded before it was analysed, the deck runs that pass with a separate
decoder that discards the PCM after feeding the analyser, while the cache
manager serves the window and jump points with the seeking decoder. Seek
tables come from the same pass.

### 11. Grid editor on windowed tracks

*(Designer's call)* The grid editor is not real-time, so it reads distant
positions (its drift check, `editor.c` ~257) through its own seeking decoder
on the compressed file in RAM, synchronously, instead of through the deck's
cache. Editor seeks that move the deck's playhead go through the normal
jump path.

### 12. Base version

1.5.6 changes only `src/od2.h` among the core audio files (12 lines; no
changes to `track.c`, `engine.c`, `library.c`, `stems.c`, `analysis.c` or the
cache format), so building on 1.5.5 and rebasing later is low-risk.

### 13. Low-res backup audio

A low-quality copy of the whole track, held in RAM, so a jump to an undecoded
position plays **on time** instead of late, and any SD stall is bridged
instead of becoming a gap.

- Format *(designer's proposal, builder to confirm by listening)*:
  11.025 kHz mono IMA-ADPCM, about 5.5 KB/s (~40 MB for 2 h).
- Built during the analysis pass (which already decodes the whole track) and
  stored next to the analysis cache; loaded with the track when the setting
  applies to it. Tracks analysed before this feature get it on their next
  analysis or in the library worker's background pass.
- On a jump to an undecoded position the deck plays the low-res audio from
  the exact target position, raises the urgent refill, and crossfades (a few
  ms, time-aligned) to full quality as soon as it is decoded. The same
  fallback covers any underrun of the full-quality window.
- Jumps to pre-decoded points never use it.

### 14. Disc play

- A windowed track whose file does not fit the RAM budget for files (in
  practice long WAV, FLAC and ALAC) is read from the SD card while playing.
  Refill reads run at a higher priority than the library worker, which
  pauses during urgent refills as in section 6.
- The same window, jump-point and low-res settings apply; the decoded window
  is the cache that keeps the card's latency away from playback.
- **File browser:** such tracks get a **yellow** row with the tag
  **"large file: disc play only"**, in the same way damaged tracks get a red
  row with DAMAGED. A damaged file stays red. The decision uses the file size
  against the current file budget, so it is shown before loading.

### 15. SD card speed test

- Runs on every start, about 2 s after the file browser has come up, in the
  background at the library worker's low priority, for about 3 s.
- Uses the largest files in the music folder. Drops them from the kernel's
  page cache first (`posix_fadvise(POSIX_FADV_DONTNEED)`) so the card, not
  RAM, is measured.
- Measures sequential read speed, then random 64 KB reads at random offsets:
  typical (median) and worst seek time.
- Pauses immediately while a deck loads or an urgent refill is pending.
- Not saved: the card may change between starts.
- Feeds the info rows: jump delay for RAM tracks = one audio block + decode
  time; for disc play = measured seek (typical and worst) + read + decode
  time. If the worst disc-play delay exceeds ~100 ms, that row is shown in
  yellow as a hint to enable low-res backup audio.

## Decided by the user

- Approach A, with the compressed file held in RAM.
- Jump points (cue, hot cues, loop, slip) pre-decoded ± a configurable time.
- A separate *Audio cache* settings sub-menu with the pre-decode time and the
  window length, showing the memory two loaded decks need.
- Window steps of 15 s; the window cannot exceed what free RAM allows.
- Background analysis pauses when a jump needs decoding.
- Decoded audio streams to the output as soon as it exists, not per chunk.
- Memory guard: trim the windows to fit and show a non-blocking 5 s message.
- No gaps in playback, ever. Undecoded jumps use a late join.
- Long files that do not fit in RAM play from the SD card, marked yellow in
  the browser as "large file: disc play only".
- *Low-res backup audio* (name chosen by the user), selectable in Audio cache:
  Off / Disc play only / All long tracks.
- Seeking: exact sample alignment plus < -90 dBFS difference, crossfaded
  joins, and low-res backup audio covering decoder convergence for formats
  that need long pre-roll.
- An SD card read/seek test in the background after the browser comes up,
  with info rows for card speed and the calculated delay of uncached jumps.

## Left to the builder

- The exact data structure for per-chunk valid ranges and the eviction
  order, as long as the audio thread stays lock-free.
- Whether seek tables live in the analysis cache (`CACHE_VER` bump) or a
  separate file.
- The memory reserve value, from measurements on the device.
- Fade length on a cold jump (a few ms).
- How the overview waveform shows which regions are currently decoded (a
  subtle marker is welcome but optional).
