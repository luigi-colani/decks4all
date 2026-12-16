# Long Tracks and Audio Cache Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Play tracks up to ~4 h on the R36 Ultra (973 MB RAM, no swap) with instant cue/loop jumps, gap-free playback and no out-of-memory kills, by decoding only a window plus pre-decoded jump points, with a new *Settings > Audio cache* sub-menu.

**Architecture:** Tracks that fit the decoding window keep today's full decode. Longer tracks are "windowed": the existing 64k-frame chunk table becomes sparse, each chunk carries an atomically published valid range, and a per-deck cache manager (decode thread) keeps the playhead window and jump points resident, decoding from a RAM copy of the compressed file or, for files too big for RAM, from the SD card ("disc play"). Jumps to undecoded positions use a late join, or low-res backup audio (11.025 kHz mono IMA-ADPCM) where enabled; the audio callback stays lock-free and never waits.

**Tech Stack:** C11 (gnu11), SDL2, dr_mp3 / dr_flac / dr_wav, minimp4 + FAAD2 + ALAC (`src/m4a.c`), POSIX threads via SDL, shell + ffmpeg test scripts, headless test mode (`OD2_TEST`, `OD2_SCRIPT`).

**Spec:** `docs/superpowers/specs/2026-12-16-long-tracks-audio-cache-design.md` (read it first; section numbers below refer to it).

## Global Constraints

- Base: branch `long-tracks` from fork `main` (upstream decks4all 1.5.5, `0ecc9f7`). Build: `make host` with `PATH=<sdl2-config shim>:$PATH` on the aarch64 host; device build `make port`.
- The audio callback never blocks, locks, allocates, touches files or calls a decoder (spec anti-goal). Cross-thread data: C11 atomics, acquire/release, as `frames_ready` today.
- No gaps in playback, ever: every test that plays audio asserts `test: N playing blocks, 0 silent (dropouts)` in the log (`src/main.c`, test mode).
- Seek accuracy: sample positions identical to a linear decode; amplitude difference after pre-roll below -90 dBFS; region joins crossfaded.
- `MAX_CHUNKS` = 10000 (4:07:40 at 44.1 kHz); `MAX_WAVE_COLS` follows the same length.
- Audio cache settings: pre-decode 1-30 s step 1 s default 5 s; window 2:00 up to the device maximum, step 15 s, default 15:00; low-res backup audio OFF / DISC PLAY ONLY (default) / ALL LONG TRACKS; memory reserve 160 MB (measure on device, Task 13).
- Low-res backup audio: 11025 Hz mono IMA-ADPCM (4 bit), ~5.5 KB/s.
- Browser disc-play row: yellow, tag text exactly `large file: disc play only`; a damaged file stays red.
- Memory-guard message: non-blocking overlay for 5 s.
- New source files start with the project's two-line GPL header (as `src/m4a.c`) and are added to `SRC` in the `Makefile` so every platform picks them up (`make print-src`).
- Keep `make checks` (split_deck, player_test, features, cover_test, sync_test, fn_layer, mixer_mode, tempo-test) as green as on the base; `features.sh` already fails on the base at the key-shift position check (upstream `2dc1fc8`) and must not fail anywhere else.
- Commits: only when the user has approved committing; author is the user alone, no Co-Authored-By or generated-with lines. README "Specific features of this fork" is updated with the feature (memory rule).

## Review Focus

1. **A second jump while a late join is still pending:** the newest target wins, the old position keeps playing until it is ready, no gap. Test in Task 8.
2. **Loop or reverse play across the edge of the window**, including a loop longer than the window and reverse play past the window's behind-part: audio stays continuous (the cache manager follows; a loop larger than the budget keeps ± pre-decode at both ends). Test in Task 7.
3. **Playing or jumping to the very end of a windowed track, and seeking past its length:** stops at the end like a full track, no read past `length_frames`. Test in Task 7.
4. **The same long file on both decks:** two independent caches whose memory is counted twice, guard trims correctly. Test in Task 10.
5. **Shrinking the window or switching low-res while both decks play:** frees memory without a gap and never evicts the chunks under either playhead or a playing deck's jump points. Test in Task 10.

---

### Task 1: Move the decoder into its own file

Pure move, no behaviour change; it makes the decoder testable on its own.

**Files:**
- Create: `src/decoder.c` (everything from `track.c` between `/* ---- decoder: any supported file` and the end of `decoder_read`/`decoder_close`, plus `is_audio_file`, `decoder_damaged`)
- Modify: `src/track.c` (remove moved code), `Makefile` (`SRC += src/decoder.c`)

**Interfaces:**
- Produces: unchanged `decoder_open`, `decoder_read`, `decoder_close`, `decoder_damaged`, `is_audio_file` (declared in `od2.h`).

- [ ] **Step 1:** Move the code; `track.c` keeps no decoder internals.
- [ ] **Step 2:** Run `make host && make checks`. Expected: same results as the base (only the known `features.sh` key-shift failure).
- [ ] **Step 3:** Commit `Move the decoder into src/decoder.c`.

### Task 1b: Save the background analysis of long tracks (cache fix)

Independent bug fix (spec section 9), done first because it hurts today: the
library worker analyses a long track, `cache_save` writes all its waveform
columns, and `cache_load_raw` rejects any file with more than `MAX_WAVE_COLS`
(`track.c`, `h.wave_cols <= MAX_WAVE_COLS`). So every long track is analysed
again at every start, in the background while playing.

**Files:**
- Modify: `src/track.c` (`cache_save`, `cache_load_raw`)
- Create: `test/cache_long.sh` (added to `checks`)

**Interfaces:**
- Produces: `cache_save` stores at most `MAX_WAVE_COLS` columns (`h.wave_cols` clamped, only those bytes written); `cache_load_raw` accepts `h.wave_cols > MAX_WAVE_COLS`, reads `MAX_WAVE_COLS` columns and ignores the rest. `CACHE_VER` unchanged, so existing caches stay valid. Applies to every writer of the cache (library worker and deck loader), and keeps working after Task 5 raises `MAX_WAVE_COLS` to ~4 h (tracks longer than that are clamped).

- [ ] **Step 1: Write the failing test** `test/cache_long.sh`: ffmpeg makes a 55-min MP3 (longer than today's 50-min `MAX_WAVE_COLS`) in a music folder; first headless run with `OD2_WAIT_LIBRARY=1` lets the library worker analyse it; second run asserts the log line `library: …: 0 folders, 1 tracks (1 already analysed)` and no `library: … -> … BPM` analysis line. Third case: a cache file written by the unfixed code (more columns than `MAX_WAVE_COLS`, produced by the first run on the base binary and copied in) is accepted: `(1 already analysed)`, and loading the track on a deck logs no `analysis:` line.
- [ ] **Step 2:** Run `sh test/cache_long.sh`. Expected: FAIL with `(0 already analysed)` on the second run.
- [ ] **Step 3:** Implement the clamp in `cache_save` and the truncating read in `cache_load_raw` (free nothing extra: allocate `MAX_WAVE_COLS * NBANDS + 1`, `fread` that many, `fseek` past the rest is unnecessary since nothing follows).
- [ ] **Step 4:** Run `sh test/cache_long.sh` and `make checks`. Expected: PASS; other checks unchanged.
- [ ] **Step 5:** Commit `Cache the analysis of tracks longer than 50 minutes`.

### Task 2: Exact seeking, memory sources, format capabilities

**Files:**
- Modify: `src/decoder.c`, `src/m4a.c`, `src/m4a.h`, `src/od2.h`
- Create: `test/seek_test.c`, `test/seek_test.sh`; `Makefile` target `seek-test`, added to `checks`

**Interfaces:**
- Produces:
  - `Decoder *decoder_open_mem(const void *data, size_t size, const char *name_for_ext, int out_rate);` (no copy; caller keeps `data` alive)
  - `int decoder_seek(Decoder *d, int64_t out_frame);` returns 0 on success; afterwards `decoder_read` yields frames from `out_frame` on, pre-roll already discarded.
  - `int64_t decoder_length(const Decoder *d);` output frames, -1 if unknown (VBR MP3 without seek table).
  - `typedef struct { int seekable; int preroll_frames; int needs_lowres; } DecoderCaps;` and `DecoderCaps decoder_caps(const Decoder *d);`
  - `int decoder_seek_table_save(Decoder *d, const char *file);` / `int decoder_seek_table_load(Decoder *d, const char *file);` (MP3: `drmp3_seek_point[]`; other formats: no-op returning 0)
  - `M4aDec *m4a_open_mem(const void *data, size_t size);` and `int m4a_seek(M4aDec *m, int64_t native_frame);`

- [ ] **Step 1: Write the failing test.** `test/seek_test.sh` generates with ffmpeg a 90 s test signal (pink noise + 1 kHz bursts every 0.5 s) as: MP3 CBR 320, MP3 VBR V2, FLAC, WAV 16-bit, AAC-LC, HE-AAC (`-profile:a aac_he`), HE-AACv2 (`aac_he_v2`), ALAC, and an MP3 at 48 kHz (resampled to 44.1). `test/seek_test.c` for each file: linear decode to a buffer; then for 40 random targets and every chunk start (`k << 16`): `decoder_seek` + read 8192 frames, and assert
  ```c
  assert(lag_of_max_xcorr(seek, linear + target, 8192) == 0);   /* sample-aligned */
  assert(max_abs_diff_db(seek, linear + target, 8192) < -90.0);  /* after pre-roll */
  ```
  and prints `seek_test: <file> ok preroll=<n> lowres=<0|1>`.
- [ ] **Step 2:** Run `make seek-test`. Expected: FAIL (`decoder_seek` undefined).
- [ ] **Step 3: Implement.** MP3: `drmp3_bind_seek_table` with points from `drmp3_calculate_seek_points` (or a loaded table), plus `drmp3_seek_to_pcm_frame`; FLAC/WAV: `drflac_seek_to_pcm_frame`, `drwav_seek_to_pcm_frame`; M4A: sample-table lookup to the access unit containing the target, start `preroll` access units earlier (AAC-LC 1; HE-AAC/HE-AACv2: the smallest count that passes the test), ALAC 0. Resampler (spec 4): on seek set `pos` from the absolute output frame `out_frame * in_rate / out_rate` (exact rational, `int64_t` math, fractional part as double), refill `ib` starting 2 input frames earlier; replace the accumulating `pos += step` by `pos = (double)n_out * in_rate / out_rate` from an output counter so linear and seek decoding agree. `needs_lowres` = 1 for a format whose pre-roll would exceed 50 ms of audio.
- [ ] **Step 4:** Run `make seek-test`. Expected: all 9 files `ok`; record each pre-roll in `decoder_caps`.
- [ ] **Step 5:** Commit `Exact seeking for all decoders`.

### Task 3: Low-res backup audio codec

**Files:**
- Create: `src/lowres.c`, `src/lowres.h`, `test/lowres_test.c`; `Makefile` target `lowres-test` in `checks`

**Interfaces:**
- Produces:
  - `typedef struct LowresEnc LowresEnc;` `LowresEnc *lowres_enc_new(int in_rate);` `void lowres_enc_feed(LowresEnc *e, const int16_t *stereo, int frames);` `int lowres_enc_finish(LowresEnc *e, const char *file);` (writes header + blocks)
  - `typedef struct Lowres Lowres;` `Lowres *lowres_load(const char *file, int out_rate);` (ADPCM stays compressed in RAM; read-only after load) `size_t lowres_bytes(const Lowres *l);` `void lowres_free(Lowres *l);`
  - `typedef struct { int64_t block; int idx, pred, step; } LowresCursor;` (caller-owned decoder state; a deck keeps one) `void lowres_cursor_reset(LowresCursor *c);` `float lowres_read(const Lowres *l, LowresCursor *c, int64_t out_frame);` mono, -1..1; sequential reads cost O(1), a jump decodes at most 1023 samples of one block. Safe on the audio thread (no allocation, no locks).
  - File format: magic `OD2L`, version 1, `in_rate`, total 11025-Hz samples, then IMA-ADPCM blocks of 1024 samples, each starting with a 4-byte header (predictor int16, step index uint8, pad) so any block decodes alone.

- [ ] **Step 1: Write the failing test** `test/lowres_test.c`: encode 60 s of a 440 Hz + 3 kHz stereo signal at 44100 Hz; assert file size within 5 % of `60 * 11025 / 2` bytes plus headers; assert `lowres_read` at 1000 random frames (fresh cursor each) equals the value from a sequential read with one cursor (random access == linear); assert SNR of the 440 Hz component vs. a 5 kHz-lowpassed reference > 20 dB; assert alignment: cross-correlation lag 0 ±2 frames at 44100 Hz.
- [ ] **Step 2:** Run `make lowres-test`. Expected: FAIL (undefined symbols).
- [ ] **Step 3: Implement.** Downsample stereo→mono 11025 Hz with a 31-tap windowed-sinc lowpass (cut 5 kHz), compensating its group delay so output stays aligned; standard IMA-ADPCM step/index tables; interpolate linearly from 11025 Hz to `out_rate` in `lowres_read`.
- [ ] **Step 4:** Run `make lowres-test`. Expected: PASS.
- [ ] **Step 5:** Commit `Low-res backup audio codec`.

### Task 4: Audio cache budget and region planning (pure logic)

**Files:**
- Create: `src/acache.c`, `src/acache.h`, `test/acache_test.c`; `Makefile` target `acache-test` in `checks`

**Interfaces:**
- Produces:
  - `typedef struct { int pre_s; int window_s; int lowres_mode; } AcacheSettings;` (`ACACHE_LOWRES_OFF=0, ACACHE_LOWRES_DISC=1, ACACHE_LOWRES_ALL=2`)
  - `typedef struct { long long window, points, files, lowres, total; } AcacheBytes;` (per deck, bytes)
  - `long long acache_pcm_bytes(double seconds, int rate);` = `seconds * rate * 4`
  - `int acache_max_window_s(long avail_mb, long long held_bytes, const AcacheBytes deck[2], int rate);` largest window in 15 s steps, ≥ 120, using reserve `ACACHE_RESERVE_MB 160`
  - `AcacheBytes acache_need(const AcacheSettings *s, int rate, int npoints, long long file_bytes, double length_s, int lowres_on);`
  - `int acache_trim(const AcacheSettings *s, long avail_mb, long long held_bytes, int rate, AcacheBytes deck[2], int playing[2], int *window_s_out);` returns 1 if trimmed; never trims points of a playing deck.
  - `typedef struct { int64_t from, to; int prio; } AcacheRegion;` `int acache_regions(int64_t playhead, int64_t slip_pos, const int64_t *points, int npoints, int64_t loop_in, int64_t loop_out, const AcacheSettings *s, int rate, int64_t length, AcacheRegion *out, int max);` (playhead window: 1/3 behind, 2/3 ahead; points ± pre; whole loop if it fits the window budget else ± pre at both ends; slip ± pre; clipped to `[0, length)`; prio 0 = under playhead … higher = evict first)
  - `int acache_evict_order(const int16_t *const *chunks, int nchunks, const AcacheRegion *r, int nr, int *out);` chunk indices not covered by any region, furthest from the playhead first.
  - `int acache_is_full_track(double length_s, int window_s, int has_stems, int seekable);` 1 when the whole track fits the window, or it has stems, or the format is not seekable.
  - `long long acache_file_budget(long avail_mb, long long held_bytes, const AcacheSettings *s, int rate);` bytes one deck may spend on a compressed file held in RAM: (available + held − reserve − 2 × (window + 10 points) − 2 × low-res of a 2 h track) ÷ 2. A file larger than this is disc play (Task 11).

- [ ] **Step 1: Write the failing tests** with the spec's numbers:
  ```c
  assert(llabs(acache_pcm_bytes(15*60, 44100) - 158760000LL) < 1000);          /* 15 min ≈ 159 MB */
  assert(llabs(acache_pcm_bytes(10, 44100) - 1764000LL) < 1000);               /* ±5 s point ≈ 1.7 MB */
  assert(acache_max_window_s(690, 0, deck_mp3_2h, 44100) % 15 == 0);
  assert(acache_max_window_s(690, 0, deck_mp3_2h, 44100) >= 120);
  /* 2 decks: window 15:00 + 10 points ±5 s + 15 MB file + 40 MB low-res = spec example 462 MB ±5 */
  assert(llabs(total_two_decks - 462LL*1000*1000) < 5LL*1000*1000);
  assert(acache_is_full_track(6*60, 900, 0, 1) == 1);
  assert(acache_is_full_track(128*60, 900, 0, 1) == 0);
  assert(acache_is_full_track(128*60, 900, 1, 1) == 1);                         /* stems: full */
  ```
  plus region tests: window split 1/3–2/3; clip at 0 and at `length`; loop longer than the window keeps only both ends; eviction never returns the playhead's chunk; `acache_trim` with `playing = {1,1}` never lowers `points`.
- [ ] **Step 2:** Run `make acache-test`. Expected: FAIL (undefined symbols).
- [ ] **Step 3:** Implement `src/acache.c` (no globals, no I/O).
- [ ] **Step 4:** Run `make acache-test`. Expected: PASS.
- [ ] **Step 5:** Commit `Audio cache budget and region planning`.

### Task 5: Track length and per-chunk valid ranges

Prepares every PCM reader for sparse chunks; full tracks behave exactly as before.

**Files:**
- Modify: `src/od2.h` (Track, `MAX_CHUNKS 10000`, `MAX_WAVE_COLS`), `src/engine.c` (`read_mono`, `read_stereo_f`, `read_mono4`, `read_mono_split4`, the interpolation fast path ~line 651, `total_frames()`), `src/stems.c`, `src/editor.c`, `src/ui.c` (length uses), `src/track.c` (loader publishes ranges)

**Interfaces:**
- Produces (in `od2.h`):
  - `Track.length_frames` (`_Atomic int64_t`, 0 = unknown); `Track.windowed` (int, set at load, never changes); `Track.disc` (int).
  - `Track.valid[MAX_CHUNKS]` as `_Atomic uint32_t` packing `lo` (16 bit) and `hi` (17 bit needed: store `hi` as frames-in-chunk 0..65536 → use `_Atomic uint64_t` with `lo | (uint64_t)hi << 32`).
  - `static inline int track_has(const Track *t, int64_t f);` and `static inline int track_run(const Track *t, int64_t f, int max);` (contiguous valid frames from `f` within its chunk, 0 if none). `track_sample()` uses `track_has`.
  - Writer side (decode thread only): `void track_publish(Track *t, int ci, int lo, int hi);` (release store; chunk pointer stored before), `void track_retire(Track *t, int ci);` (set range empty, then defer `free` until the engine's block counter `g_eng.blocks` has advanced by 2, via a small retire queue in `track.c`).
- Consumes: nothing new.

- [ ] **Step 1:** Replace every `frames_ready` comparison in PCM readers with `track_run`/`track_has`; full tracks publish `[0, n)` per chunk as they fill and keep updating `frames_ready` for UI progress. Length users (`total_frames()`, UI, editor) read `length_frames` when non-zero.
- [ ] **Step 2:** Run `make host && make checks`. Expected: unchanged results vs. Task 1.
- [ ] **Step 3:** Run the ASan build (`make host CFLAGS="-O1 -g -fsanitize=address,undefined" HOST_FLAGS="-fsanitize=address,undefined"`) with `test/player_test.sh`. Expected: no sanitizer report.
- [ ] **Step 4:** Commit `Per-chunk valid ranges and track length`.

### Task 6: Settings > Audio cache sub-menu

**Files:**
- Modify: `src/od2.h` (`SET_ACACHE`, `NACACHEROWS 3`, Settings fields `acache_pre_s`, `acache_window_s`, `acache_lowres`), `src/settings.c` (row name/value/change, load/save keys `acache_pre_s`, `acache_window_s`, `acache_lowres`, entry in `SETTINGS_ORDER` after `SET_AUDIO`, title `"Audio cache (long tracks, memory)"`), `src/main.c` (sub-menu navigation, `g_ui.sub == 9`, hold-to-repeat like other numeric rows), `src/ui.c` (`draw_acache()` modelled on `draw_gain()`)

**Interfaces:**
- Consumes: Task 4 (`acache_need`, `acache_max_window_s`), `mem_available_mb()` (`stems.c`).
- Produces: `const char *acache_row_name(int i); void acache_row_value(int i, char *b, size_t n); void acache_row_change(int i, int dir);` `void acache_apply(void);` (pushes settings to the cache managers, Task 7).

Row texts (exact): `Jump point pre-decode` → `± 5 s`; `Decoding window` → `15:00`; `Low-res backup audio` → `OFF` / `DISC PLAY ONLY` / `ALL LONG TRACKS`. Status panel lines as in spec section 7: memory breakdown for two decks, using the loaded tracks' real file sizes and point counts, or a 2 h 320 kbps MP3 with 10 points per deck when no long track is loaded; `Largest window this device allows: m:ss`; SD card and jump-delay rows showing `measuring…` until Task 12 provides results.

- [ ] **Step 1: Write the failing test** `test/acache_settings.sh`: headless run with `OD2_SCRIPT="0:settings=1,0:sub=9,0:subsel=1,1:press=RIGHT,1:release=RIGHT,2:settings=0"`; assert `settings.conf` then contains `acache_window_s = 915` (900 + one 15 s step) and a second run keeps it; screenshot `shot=` of the page is produced without error.
- [ ] **Step 2:** Run it. Expected: FAIL (no key in settings.conf).
- [ ] **Step 3:** Implement; window clamps to `[120, acache_max_window_s(...)]` in 15 s steps; pre-decode `[1, 30]`.
- [ ] **Step 4:** Run the test and `make checks`. Expected: PASS; existing checks unchanged.
- [ ] **Step 5:** Commit `Settings > Audio cache`.

### Task 7: Windowed loading and the cache manager

**Files:**
- Create: `src/pcmcache.c` (per-deck cache manager thread)
- Modify: `src/track.c` (load-time mode decision, file into RAM, analysis pass with a second decoder, seek-table handling; the cache fix itself is Task 1b), `src/engine.c` (hand playhead/jump points to the manager), `src/editor.c` (own decoder for the drift check), `src/od2.h`, `Makefile`
- Create: `test/long_track.sh`

**Interfaces:**
- Consumes: Task 2 (`decoder_open_mem`, `decoder_seek`, `decoder_caps`, seek tables), Task 4 (`acache_is_full_track`, `acache_regions`, `acache_evict_order`), Task 5 (`track_publish`, `track_retire`).
- Produces:
  - `PcmCache *pcmcache_start(Track *t, const AcacheSettings *s);` `void pcmcache_stop(PcmCache *c);`
  - `void pcmcache_hint(PcmCache *c, int64_t playhead, int64_t slip_pos, const int64_t *points, int n, int64_t loop_in, int64_t loop_out);` (called from the UI/engine side outside the callback, or via an atomic snapshot the callback writes; no locks in the callback)
  - `void pcmcache_urgent(PcmCache *c, int64_t frame);` (lock-free request, used by Task 8)
  - `int pcmcache_ready_at(const PcmCache *c, int64_t frame);`
  - Track field `PcmCache *cache` (NULL for full tracks); seek table file `<cache>/<hash>.seek`.

- [ ] **Step 1: Write the failing test** `test/long_track.sh`: ffmpeg makes a 70-min MP3 (pink noise with a 1 kHz click every beat at 125 BPM) and `settings.conf` with `acache_window_s = 120`, `acache_pre_s = 5`. Headless runs assert:
  - log `load: … decoded` reports a length of 4200.0 s (no 50:43 cut);
  - peak `g_pcm_bytes` (new log line `pcm: peak N MB`) ≤ 2 min window + points + 10 % (≈ 25 MB), not ~700 MB;
  - play from 50:30 for 60 s and loop 3000–3010 s for 30 s and reverse-play 20 s from 1000 s: `0 silent (dropouts)` (Review Focus 2);
  - seek to 4199 s, play 5 s: deck stops at the end, `A.seek=5000` clamps to the end (Review Focus 3);
  - a second start logs `(1 already analysed)` for the folder (regression check for Task 1b at 70 min, with the raised `MAX_WAVE_COLS`);
  - the grid editor drift check on the windowed track returns the same value as on a full decode of a 10-min excerpt (log line from `editor.c`).
- [ ] **Step 2:** Run `sh test/long_track.sh`. Expected: FAIL (cut at 3043.5 s).
- [ ] **Step 3: Implement** the load path: `acache_is_full_track()` decides once; windowed tracks read the file into RAM if it fits the file budget (else `t->disc = 1`, Task 11), start `pcmcache`, run the analysis with a second decoder that discards PCM (seek table + low-res written in the same pass, Task 9); the manager decodes regions in priority order, publishes per block, evicts by `acache_evict_order`; it re-plans when the playhead changes chunk or a point changes.
- [ ] **Step 4:** Run `sh test/long_track.sh`, `make checks`, and the ASan player test. Expected: all PASS, no sanitizer report.
- [ ] **Step 5:** Commit `Windowed decoding for long tracks`.

### Task 8: Late join, urgent refill, analysis pause, play-after-load

**Files:**
- Modify: `src/engine.c` (`jump_to`, render loop, play), `src/library.c` (pause on urgent), `src/pcmcache.c`, `src/od2.h`, `test/long_track.sh`

**Interfaces:**
- Consumes: Task 7 (`pcmcache_urgent`, `pcmcache_ready_at`).
- Produces: `Deck.join_target` (double frames, < 0 none), `Deck.join_t0` (int64 engine output frame counter at the request); global `_Atomic int g_urgent` (count of pending urgent refills; `library.c` waits while `g_loaders > 0 || g_urgent > 0`); log line `join: target %.3f s landed %+.1f ms late`.

- [ ] **Step 1: Write the failing test** (append to `test/long_track.sh`): with the 2-min window, script jumps `A.seek=2000`, `A.seek=3500`, then within one block `A.seek=500` (Review Focus 1), and a hot cue set at 1200 s then called from 3000 s. Assert: `0 silent (dropouts)`; every `join:` line's landed position equals target + frames rendered since the request ÷ rate within one block (12 ms); the hot cue call logs no `join:` (pre-decoded, instant); the last of the overlapping jumps wins; `library:` analysis logs a pause while `g_urgent > 0`; PLAY pressed in the same block as the load starts playback without silent blocks.
- [ ] **Step 2:** Run it. Expected: FAIL (silent blocks after cold jumps).
- [ ] **Step 3: Implement.** `jump_to` on a windowed track: if `pcmcache_ready_at(target)` → jump as today; else set `join_target`, `join_t0`, `pcmcache_urgent`, keep `pos`. In the render loop: while a join is pending, compute `want = join_target + (frames_out - join_t0) * speed`; when `track_run(t, want, block) > 0`, crossfade (use the deck's existing `declick` mechanism, ~5 ms) from the old position to `want` and clear the join. `g_urgent` increments in `pcmcache_urgent`, decrements once the manager has 3 s decoded at the target. PLAY on a deck whose cue region is not ready is latched and executed when ready. The cache manager thread runs at the loader's priority (`lower_priority(8)`), library worker stays at 15.
- [ ] **Step 4:** Run `sh test/long_track.sh` and `make checks`. Expected: PASS.
- [ ] **Step 5:** Commit `Gap-free late join for jumps on long tracks`.

### Task 9: Low-res backup audio in the engine

**Files:**
- Modify: `src/track.c` (encode during the analysis pass, `<cache>/<hash>.lowres`, load per setting and per `decoder_caps().needs_lowres`), `src/library.c` (background pass creates missing `.lowres` for long tracks already analysed), `src/engine.c` (fallback reads), `test/long_track.sh`

**Interfaces:**
- Consumes: Task 3 (`lowres_enc_*`, `lowres_load`, `lowres_read`, `LowresCursor`), Task 8 (join state).
- Produces: `Track.lowres` (`Lowres *`, NULL if not used); log line `lowres: bridged %.1f ms`.

- [ ] **Step 1: Write the failing test** (append): with `acache_lowres = 2`, the cold jumps of Task 8 log `join:` with `landed +0.0 ms late` (on time) and `lowres: bridged` lines; `0 silent (dropouts)`; with `acache_lowres = 0` behaviour equals Task 8; an HE-AAC long file (if `decoder_caps` flags `needs_lowres`) gets low-res even with the setting OFF.
- [ ] **Step 2:** Run it. Expected: FAIL.
- [ ] **Step 3: Implement.** On a cold jump with `t->lowres`: jump on time, render from `lowres_read` (mono to both channels) until `track_run` covers the position, then crossfade ~5 ms to full quality. Same fallback when the playhead meets an undecoded frame for any reason (underrun), instead of silence.
- [ ] **Step 4:** Run the tests and `make checks`. Expected: PASS.
- [ ] **Step 5:** Commit `Low-res backup audio for on-time jumps`.

### Task 10: Memory guard, trimming and the 5 s message

**Files:**
- Modify: `src/ui.c` (`ui_toast_for`), `src/od2.h`, `src/track.c`/`src/pcmcache.c` (apply trims), `src/settings.c` (`acache_apply`), `src/stems.c` (`mem_available_mb` test override), `test/long_track.sh`

**Interfaces:**
- Consumes: Task 4 (`acache_trim`), Task 7.
- Produces: `void ui_toast_for(Uint32 ms, const char *fmt, ...);` (`ui_toast` stays 1600 ms); env override `OD2_MEMAVAIL_MB` read by `mem_available_mb()` in test mode; message text `Audio cache trimmed to %d:%02d per deck (low memory)`.

- [ ] **Step 1: Write the failing test** (append): `OD2_MEMAVAIL_MB=300`, the same 70-min file loaded on **both** decks (Review Focus 4), window 15:00: assert a log line with the trim message, the effective window ≤ what 300 MB allows, `0 silent (dropouts)` while both play; then, while both play, the script lowers the window to 2:00 and switches low-res to ALL (Review Focus 5): no silent blocks, `pcm: now N MB` drops, and no chunk under a playhead or a playing deck's jump point is evicted (assert via a debug counter `pcmcache: evicted protected 0`).
- [ ] **Step 2:** Run it. Expected: FAIL.
- [ ] **Step 3:** Implement: re-plan on load, on settings change and every 2 s; `acache_trim` result goes to both managers; toast via `ui_toast_for(5000, …)`; configured value stays in `g_set` and is restored when memory allows; a load is refused only if minimum window + file + points do not fit (`ui_toast_for(5000, "Not enough memory for this track")`).
- [ ] **Step 4:** Run the tests and `make checks`. Expected: PASS.
- [ ] **Step 5:** Commit `Memory guard trims the audio cache`.

### Task 11: Disc play and yellow browser rows

**Files:**
- Modify: `src/track.c` (disc mode: decoder opened on the file, refill reads at manager priority), `src/library.c` (row flag), `src/od2.h` (`RL_DISCPLAY = 16`), `src/ui.c` (row colour and tag), `test/long_track.sh`

**Interfaces:**
- Consumes: Task 4 (`acache_file_budget`), Task 7.
- Produces: `int library_is_discplay(long long file_bytes, double length_s);` used by the browser; tag string `large file: disc play only`.

- [ ] **Step 1: Write the failing test** (append): with `OD2_MEMAVAIL_MB=200`, a 70-min FLAC is loaded: log shows disc mode, play/jump script gives `0 silent (dropouts)`; browser screenshot (`browser=1`, `shot=`): the FLAC row's pixel at the row's left margin is yellow-tinted (R and G > B + 60), the damaged test file (copy of `badtest/broken.m4a` pattern) stays red, and `ui.c` draws the exact tag text.
- [ ] **Step 2:** Run it. Expected: FAIL.
- [ ] **Step 3:** Implement; yellow = `mixc(BG, {220,190,40}, lum(BG)>0.55?0.35:0.45)`, selection `cola(YELLOW_,120)`, mirroring the red damaged rows (`ui.c` ~2746); damaged takes precedence.
- [ ] **Step 4:** Run the tests and `make checks`. Expected: PASS.
- [ ] **Step 5:** Commit `Disc play for files too large for RAM`.

### Task 12: SD card speed test and jump-delay rows

**Files:**
- Create: `src/sdtest.c`, `src/sdtest.h`, `test/sdtest_test.c` (`Makefile` target in `checks`)
- Modify: `src/main.c` (start ~2 s after the browser is first drawn), `src/ui.c` (`draw_acache` rows)

**Interfaces:**
- Produces: `typedef struct { int done; double read_mbs, seek_typ_ms, seek_worst_ms; } SdResult;` `void sdtest_start(const char *music_dir);` `SdResult sdtest_result(void);` `double acache_jump_delay_ms(int disc, int worst, const SdResult *r, int block_frames, int rate, double decode_ms);` (RAM: one block + decode; disc: + seek + 64 KB read at `read_mbs`).

- [ ] **Step 1: Write the failing test** `test/sdtest_test.c`: `acache_jump_delay_ms(0, 0, &r, 512, 44100, 1.0)` ≈ 12.6 ms; with `r = {1, 38.0, 2.1, 46.0}`: disc typical ≈ 12.6 + 2.1 + 1.7, worst ≈ 12.6 + 46 + 1.7 (±0.5); and the yellow hint threshold `> 100 ms`. A headless run logs `sdtest: read %.1f MB/s seek %.1f ms typ %.1f ms worst` within 8 s of start and pauses (log `sdtest: paused`) while a deck loads.
- [ ] **Step 2:** Run it. Expected: FAIL.
- [ ] **Step 3:** Implement: thread at niceness 15; pick the 3 largest audio files under the music dir; `posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED)` (Linux only, no-op elsewhere); 1.5 s sequential reads of 1 MB, then 64 KB reads at random offsets for 1.5 s; median and maximum; not saved. Rows read `measuring…` until `done`.
- [ ] **Step 4:** Run the tests and `make checks`. Expected: PASS.
- [ ] **Step 5:** Commit `SD card speed test and jump-delay info`.

### Task 13: Documentation and device verification

**Files:**
- Modify: `README.md` (fork section: long tracks, Audio cache, disc play, low-res backup audio; measured results), `port/decks4all/CONTROLS.md` (Audio cache page, yellow rows), `docs/ARCHITECTURE.md` (windowed tracks, cache manager, late join), `docs/CHANGELOG.md` (*Unreleased*), `src/acache.h` (`ACACHE_RESERVE_MB` from measurement)

- [ ] **Step 1:** `make port`; deploy `decks4all.aarch64` to the R36 (back up the current binary first); start the monitor (`/tmp/d4a_mon.sh`, writes `/roms/ports/decks4all/stability/`).
- [ ] **Step 2:** On the device, with the 128:37 min "Carina Posse" MP3 on deck A and another long mix on deck B: play 30 min, jump around, set hot cues, loop. Expected: no crash, no OOM line in `stability/kmsg.txt`, RSS in `mem.txt` stays below the Audio cache page's "Two decks need up to" figure + ~120 MB base; full length (128:37) reachable; the user confirms no audible gaps.
- [ ] **Step 3:** Measure the base memory (RSS before loading tracks) and the library-analysis peak; set `ACACHE_RESERVE_MB` accordingly.
- [ ] **Step 4:** Update the docs with the measured numbers.
- [ ] **Step 5:** Commit `Docs: long tracks and Audio cache`.
