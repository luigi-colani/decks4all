# Decks4all 1.6.3 enhanced features fork (R36 ULTRA tested)

Use 1.6.3 on the host and controllers for client headphone cue and local
grid preview in library sharing. See the [multiplayer setup](platform/ios/README.md#connect-to-a-mac-host).

A single- or double-deck DJ player written in C11 on SDL2.

> **This is a fork of [kimschultzdev/decks4all](https://github.com/kimschultzdev/decks4all),
> based on upstream 1.6.3 (commit `d3d308a`).** Its M4A (AAC and Apple
> Lossless) playback, decoder hardening, damaged-file detection and
> drift-compensated two-device headphone cue have been merged upstream, and
> since 1.6.3 its exact seeking
> ([#32](https://github.com/kimschultzdev/decks4all/pull/32)) and the headphone
> level in 1 % steps
> ([#36](https://github.com/kimschultzdev/decks4all/pull/36)). On
> top of 1.6.3 the fork adds **long-track support** (DJ mixes of up to about
> four hours on a 1 GB device: windowed decoding, gap-free jumps, low-res
> backup audio, disc play and the *Audio cache* settings page), which is
> proposed upstream as
> [#33](https://github.com/kimschultzdev/decks4all/pull/33)
> ([#22](https://github.com/kimschultzdev/decks4all/pull/22), the analysis
> cache for long tracks, is merged). **Bluetooth output**
> ([#34](https://github.com/kimschultzdev/decks4all/pull/34)) and **stick
> lights** ([#35](https://github.com/kimschultzdev/decks4all/pull/35)) are
> proposed upstream too. In this fork only: **recording the set** to WAV,
> FLAC or MP3, **USB sticks and a Samba share** as music folders, a limit for
> the background analysis, the system time in the settings, and **stick
> effect settings** (an Effect settings page, four stick curves, a maximum
> strength, a stick dead zone) with the new FREEZE, SWELL and
> RESPONSE effects and a stepless ROLL and GATE (RESPONSE also plays your own WAV files). See
> [Specific features of this fork](#specific-features-of-this-fork).
>
> Upstream's additions from 1.5.6 to 1.6.3 (FN layer hot cues, the shared
> browser with independent browsing per controller, touch controls, Bonjour
> discovery, the Wi-Fi hotspot, the client headphone cue and local grid
> preview, the tabbed settings, the repaired client library sharing, the repaired Nintendo Switch build) are
> included; see
> [What the merges with 1.6.1 to 1.6.3 changed](#what-the-merges-with-161-to-163-changed).
> The 1.6.3-based build has passed the checks on a Raspberry Pi 5, except
> `test/features.sh`, which fails upstream as well
> ([For developers](#for-developers)). `test/client_deck.sh` failed once, in two
> of its four setups after a reconnect, and passed when repeated. On the
> R36 Ultra this build works: mixes of about two hours, the headphone cue over
> Bluetooth and the new RESPONSE sounds have been tested there. The log of a
> six-minute session with one deck shows a steady 61 fps during playback and no
> out-of-memory kill.
> The 1.6.1-based build had a 40 s headless run (a short track and a 2:08 h mix with a
> jump, no out-of-memory kill), and playback through two USB audio interfaces
> and over Bluetooth, all on one
> [USB 2.0 hub](#5-usb-hub-on-the-otg-port), has been tested. The stick
> lights, the recording and the USB sticks work there too. Multiplayer works there
> too. The measurements below come from the earlier builds.
>
> **Tested only on the Anbernic R36 Ultra**, running the arkos4clone 20261202
> test image (Linux 7.3.7); see [Installing on the R36 Ultra](#installing-on-the-r36-ultra).
> The fork has only been tested on that device (aarch64). The
> other upstream targets (other handhelds, desktops, Android) have not been
> tested by this fork; the Windows build has been compiled, but not run.

See [setup and controls](port/decks4all/CONTROLS.md) for two-player
WiFi control/library sync, beat master handoff, reference waveform, DVS and XML import.
[release notes](docs/CHANGELOG.md) and the [goal status audit](docs/GOAL_STATUS.md)
include compatibility and test limits.
Use a trusted private LAN. Control and library metadata are unencrypted; audio always stays local.
Build Android on Apple Silicon with `make android-tools` followed by
`make android`. Both ABIs use the same engine and SDL2. See
[Android packaging](platform/android/README.md).

For the iPhone developer build, run `make ios-project` on a Mac and follow
the [iPhone setup and touch controls](platform/ios/README.md).

- Made for 720x720 (should adapt to others) Linux handhelds and tuned on the Anbernic R36 Ultra
  (RK3326, 4x Cortex-A35, Mali-G31, ROCKNIX). Packaged for PortMaster.
- Also runs on Windows, macOS and Linux desktops.

The PortMaster build uses Cortex-A35 `-O3` scheduling and omits the frame
pointer. Desktop and Android builds retain the portable `-O2` profile.

Created by **Kim Schultz** · @kimschultz.jpg · kimschultz.com.br

## Contact & bug reports

decks4all is made by **Kim Schultz** · Instagram [@kimschultz.jpg](https://instagram.com/kimschultz.jpg) · [kimschultz.com.br](https://kimschultz.com.br)

Found a bug, or something that doesn't feel right? I'd really love to hear
about it. Please send me a message on Instagram,
**[@kimschultz.jpg](https://instagram.com/kimschultz.jpg)**. It helps a lot if
you tell me:

- which device or computer you're on (and the screen size, if it's a handheld),
- what you were doing when it happened,
- and, if you can, the `log.txt` file:
  - handhelds: `roms/ports/decks4all/log.txt`
  - Windows: `%APPDATA%\decks4all\log.txt`
  - macOS: `~/Library/Application Support/decks4all/log.txt`
  - Linux: `~/.local/share/decks4all/log.txt`

Ideas and feature wishes are welcome too. Thank you for playing with it!

Problems with the R36 Ultra setup described under
[Installing on the R36 Ultra](#installing-on-the-r36-ultra), or with the
features listed under
[Specific features of this fork](#specific-features-of-this-fork), can be
reported on this fork's issue tracker.

## Specific features of this fork

**In this fork, not (fully) in upstream yet**

- [Long tracks](#long-tracks-windowed-decoding-and-the-audio-cache): mixes of
  an hour and more on 1 GB of RAM, with an audio cache (proposed upstream,
  partly merged)
- [Bluetooth output](#bluetooth-output): headphones or a speaker as master or
  headphone cue (proposed upstream, [#34](https://github.com/kimschultzdev/decks4all/pull/34))
- [Stick lights](#stick-lights): the LED rings of the R36 Ultra show what the
  decks do (proposed upstream, [#35](https://github.com/kimschultzdev/decks4all/pull/35))
- [Stick effects](#stick-effects): settings for each stick effect, a response
  curve and a maximum strength, a stepless ROLL and GATE, and the FREEZE,
  SWELL and RESPONSE effects
- [Recording the set](#recording-the-set) to WAV, FLAC or MP3
- [USB sticks and a Samba share](#usb-sticks-and-a-samba-share): sticks that
  can be pulled out when idle, a network folder, read-only
- [Analysis limit](#analysis-limit) for very large folders
- [System time](#system-time): see and set the clock in Settings > ADVANCED

**Developed here, in upstream since 1.6.3**

- Cue level in 1 % steps that keep going while held
  ([#36](https://github.com/kimschultzdev/decks4all/pull/36))
- Exact seeking in every format, the base of the long tracks
  ([#32](https://github.com/kimschultzdev/decks4all/pull/32))

**Developed here, in upstream since 1.5**

- [M4A playback](#m4a-playback-aac-and-apple-lossless): AAC and Apple Lossless
- [Decoder hardening](#decoder-hardening)
- [Damaged-file detection](#damaged-file-detection)
- [Headphone/master cue sync](#headphonemaster-cue-sync-on-a-second-output):
  lines up two sound cards

**Also here**

- [What the merges with 1.6.1 to 1.6.3 changed](#what-the-merges-with-161-to-163-changed)
- [Installing on the R36 Ultra](#installing-on-the-r36-ultra), with
  [two-device routing](#4-two-device-routing) and the
  [USB hub](#5-usb-hub-on-the-otg-port)

The features already in upstream were contributed in pull requests
[#14](https://github.com/kimschultzdev/decks4all/pull/14),
[#15](https://github.com/kimschultzdev/decks4all/pull/15),
[#16](https://github.com/kimschultzdev/decks4all/pull/16). They were merged
on 2026-12-16 and ship with upstream since decks4all 1.5, and are kept here
as technical documentation. Each commit message records its own test
results. [`THIRD_PARTY.md`](THIRD_PARTY.md) documents every change made to
the vendored libraries.

### What the merges with 1.6.1 to 1.6.3 changed

**1.6.1.** Upstream 1.6 replaced the settings submenus with 13 tabs (L1 / R1). The
fork's settings moved with them:

- **Audio cache** is a page in the ADVANCED tab, **Stick lights** one in the
  APPEARANCE tab (only where the LED rings exist). BLUETOOTH is among the
  devices in AUDIO OUTPUTS.
- **Cue level** (CUE & HEADPHONES) keeps its 1 % steps and the timed repeat
  while held (`test/cue_level.sh` covers the tab).
- The old routing page had a status panel, which the tabs do not. One line in
  the help panel of AUDIO OUTPUTS and CUE & HEADPHONES now says what is
  really open: the Bluetooth state and its whole delay, else the master and
  headphone outputs with drift and dropouts.
- **Library client:** upstream plays a controller's cue copy in stereo on the
  headphone device. The fork's checks for outputs that come back follow that
  routing, and leave the outputs alone while the link is up, because
  reopening them ends it. Not tested with real devices.

**1.6.2.** Upstream repaired library sharing for a one-deck client: its
headphone cue follows the host's deck, and grid and hot cue edits are saved on
the host. Nothing of the fork had to change for it. A client's copy of a long
track is decoded around the playhead only, so a jump of the host lands there a
moment later; `test/follow_long.sh` checks that it lands once and in the right
place, although the host's position arrives 40 times a second meanwhile.

**1.6.3.** Upstream took over the exact seeking and the headphone level in 1 %
steps from this fork. The fork keeps its longer version of the decoder, which
can also stop a scan and estimate a track's length. New from upstream is a
Nintendo Switch build that starts; this fork has not built or tried it.

### Long tracks: windowed decoding and the Audio cache

Developed on the branch `long-tracks` and merged into this fork's `main`.
Proposed upstream in three pull requests:
[#22](https://github.com/kimschultzdev/decks4all/pull/22) (caching the
analysis of tracks over 50 minutes; merged 2026-12-18),
[#32](https://github.com/kimschultzdev/decks4all/pull/32) (exact seeking; merged 2026-12-28)
and [#33](https://github.com/kimschultzdev/decks4all/pull/33) (everything
else; open). They replace the closed
[#23](https://github.com/kimschultzdev/decks4all/pull/23) and
[#24](https://github.com/kimschultzdev/decks4all/pull/24).

#### The problem

Upstream decodes a whole track into RAM as 16-bit stereo PCM (10.6 MB per
minute at 44.1 kHz) and caps it at 2^27 frames (50:43.5). A two-hour DJ mix
stopped there, needed 545 MB for those 50 minutes, and the R36 Ultra
(973 MB, no swap) ran out of memory once the background analysis added to
it. Long tracks were also never cached (their analysis had more waveform
columns than the cache loader accepted), so every start analysed them
again.

#### How long tracks play

- **Windowed tracks:** a track longer than the *decoding window* keeps its
  compressed file in RAM and decodes only:

  - a window around the playhead (1/3 behind, 2/3 ahead);
  - +- *pre-decode* seconds around every jump point: cue, hot cues and
    their loop ends, memory cues and their outs, the loop, a pending LOOP IN
    and the slip position.

  A cache manager thread per track (`src/pcmcache.c`) decodes these regions
  with its own seeking decoder, publishes every 4096-frame block as soon as
  it is decoded (per-chunk valid ranges, read lock-free by the audio
  thread) and frees what is no longer needed (published empty first, freed
  250 ms later). Shorter tracks are decoded in full exactly as before.
  Limit: 4:07:40 at 44.1 kHz.

- **Exact seeking:** `decoder_seek()` lands on exactly the same samples as
  a decode from the start, with less than -90 dBFS difference:

  - MP3 through a seek table (4 points per second), built on the first
    seek and saved in the cache folder;
  - FLAC, WAV and AIFF natively;
  - M4A by access unit, with one unit of AAC pre-roll. FAAD2's PNS noise is
    seeded per access unit so AAC seeks are exact as well
    ([`THIRD_PARTY.md`](THIRD_PARTY.md)).

  HE-AAC could not be tested (no encoder available) and always gets
  low-res backup audio.

- **No gaps:** a jump to a pre-decoded point is instant. A jump anywhere
  else keeps the old position playing and *joins late* at target + the
  elapsed time as soon as a block is decoded there, so beat phase and sync
  stay correct (12-35 ms late on the test host, about 23 ms on the R36
  Ultra). While a jump waits, the background library analysis pauses. PLAY
  at an undecoded position starts as soon as the audio is there.

- **First jump on a long MP3:** without a saved seek table the first jump
  waits for the table to be built (4.5 s for a two-hour mix on the R36
  Ultra with the library idle, 9.7 s while it analyses). The waiting jump
  asks for its current landing point every 0.5 s, so it lands at target +
  elapsed time as soon as the table is there.

- **Disc play:** a file larger than the per-deck file budget is decoded
  straight from the SD card instead of being held in RAM. The browser
  marks it with a yellow row and the tag `large file: disc play only`.

  - **The budget** is what is left of the free memory after both decks'
    decoding windows, their jump points and their low-res copies (160 MB
    kept in reserve). It follows the window set: a smaller window keeps a
    larger file in RAM. With the default 5:00 window a two-hour 128 kbps MP3
    (115-125 MB) stays in RAM on the R36 Ultra; with 15:00, files over about
    60 MB play from the card. The yellow rows follow a change of the
    window at once.
  - **Before the analysis** a track is flagged from the length in its
    header: MP3 from the Xing/Info or VBRI frame count, or the first frame's
    bitrate; FLAC from STREAMINFO; M4A from its media header; WAV and AIFF
    from the file size alone (as 16-bit stereo at 44.1 kHz).
  - **Controllers** (two-player Wi-Fi) show the host's yellow rows: the
    host sends the remote library flag `RL_DISCPLAY` (32; 1.5.7 took 16 for
    `RL_NEW`), worked out from the host's memory and window. Since 1.5.8
    each controller has a library view of its own, so the flag is set when
    that view is read, and worked out again 0.3 s after the last change of
    the host's window; the rows are sent again only if a flag changed.

- **Memory guard:** every 2 s, and whenever a deck gets a track, the
  windows are fitted into the free memory (160 MB reserve). Only decks that
  hold a long track share the room. If the windows must shrink, a
  non-blocking message says so for 5 s, and the setting comes back when
  memory allows (a minute or more at a time, so small swings do not make
  it flap). Jump points are never dropped.

- **Caching off:** *Caching (long tracks)* OFF decodes every track in full
  again, for platforms with plenty of memory. It can be switched off with
  3 GB free, or on a system that does not report its memory. A track that
  does not fit at load time is windowed after all, and plays from the disk
  if its file is too big for RAM.

#### Low-res backup audio

An 11025 Hz mono IMA-ADPCM copy of the whole track (about 5.5 KB/s, 40 MB
for two hours). A jump to an undecoded point then happens on time: the deck
plays the copy (faded in over 96 samples, 2.2 ms, like every jump) and,
checking at every audio block (512 samples, 11.6 ms on the R36 Ultra),
crossfades linearly into full quality over 256 samples (5.8 ms at
44.1 kHz) once that is decoded; both are read at the same position and
speed, so they stay in phase. The copy also bridges any underrun instead
of silence.

- **For which tracks** (*Low-res backup audio*): OFF; *disc play only*
  (default): long tracks that play from the SD card; *all long tracks*.
  HE-AAC always gets one.

- **When it is made:**

  - by the library in the background (*Low-res in background*, default
    ON), in the same pass as the analysis, or in a pass of its own for a
    track analysed before. A long track then has its copy on its first
    load. Changing either setting makes the library look again;
  - otherwise on a deck's first load, in the same pass as the analysis,
    after the deck is already playable. Until it is there, jumps join late.

- **How it is made:** written to the cache folder as it is made (not held
  in RAM), and saved before the beat grid is finished. Writers of the same
  file (two decks, or a deck and the library) each use their own temporary
  file.

- **How long it takes** on the R36 Ultra, for a 128:38 MP3 test track (42.9 MB copy):

  | Situation                                            | Time                                      |
  | ---------------------------------------------------- | ----------------------------------------- |
  | copy only (analysis already cached), library alone   | 118 s                                     |
  | analysis and copy in one pass, library alone         | 264 s (295 s until the analysis was done) |
  | another two-hour mix, while a deck played and jumped | 253 s                                     |

  The process used at most 93 MB while the library made a copy alone. Each
  copy is logged with its time:
  `library: <file> low-res backup audio 42.9 MB (118.1 s)`.

#### The cache folder

Next to the analysis of each track (`<hash>.od2`, damage check `<hash>.chk`)
the folder `data/cache` holds:

- `<hash>.seek`: an MP3's seek table;
- `<hash>.lowres`: its low-res backup audio.

The name comes from the file name, size and date, so a moved track keeps
its cache and a changed one gets a new one. Seek tables and low-res copies
end with the path of their track. When the library starts it removes:

- those of a track that changed;
- those of a track that is gone and was not used for 30 days (a loaded
  track marks its files as used; a track on an unplugged drive keeps them
  for a while);
- temporary files older than an hour.

The whole folder can be deleted while decks4all is not running; everything
in it is rebuilt. Hot cues (`.cues`), grid edits (`.grid`) and gain
settings (`.gain`) are kept in the same folder and would be lost with it.

#### Settings > ADVANCED > Audio cache

| Row                   | Values                                           | Default        |
| --------------------- | ------------------------------------------------ | -------------- |
| Jump point pre-decode | +-1 to 30 s                                      | +-5 s          |
| Decoding window       | 2:00 min up to what memory allows, in 15 s steps | 5:00 min       |
| Low-res backup audio  | OFF / DISC PLAY ONLY / ALL LONG TRACKS           | DISC PLAY ONLY |
| Low-res in background | ON / OFF                                         | ON             |
| Caching (long tracks) | ON / OFF (decode in full)                        | ON             |

Below the rows the page shows:

- what the two decks need (window, jump points, compressed files in RAM,
  low-res copies): the loaded long tracks' own figures, and a two-hour
  128 kbps reference for an empty deck;
- the free memory and the largest window the device allows;
- the file size above which long tracks play from the SD card;
- the SD card's read speed and seek times, measured a few seconds after
  start;
- the delay of a jump to an undecoded point: with the compressed track in
  RAM, with disc play, and with low-res audio.

#### Fixes found on the way

- **Folders of long M4A tracks froze the browser:** the length of a track
  that is not analysed yet came from its sample table, read byte by byte
  with a jump in the file for each one (1.2 million for two hours). On the
  R36 Ultra a folder of 64 such tracks took 98 s to open. The length now
  comes from the file's header, and loading reads the table without the jumps
  (0.04 instead of 0.33 s on a Raspberry Pi 5). The same folder on the R36
  Ultra: 0.6 s, with the start of the app (measured without display and sound).
- The analysis cache now stores long tracks (they were analysed again on
  every start).
- An integer overflow in the analysis' kick phase search crashed on tracks
  over 69.9 minutes.
- A file that decodes shorter than its header says ends where its audio
  ends.
- Unloading a long MP3 no longer waits for its seek table scan. MP3s held
  in RAM are read through decks4all's own reader, because dr_mp3's memory
  mode bypassed the check of the stop flag.

#### Tests

- **`test/long_track.sh`:** a generated 70-minute MP3 with a 2-minute window,
  every run without a single silent block:
  - forward play, a loop longer than the window, reverse play;
  - five late joins, a pre-decoded hot cue, two jumps in one audio block,
    the end of the track, a jump past it;
  - a slow first seek (simulated): the jump still lands;
  - low-res jumps on time, without a hard cut;
  - two decks with 260 MB free (trimmed, with the message), lowering the
    window while both play, 5:00 windows with 380 MB (not trimmed);
  - disc play with 200 MB free, including the yellow browser row; caching
    off, and caching off without the memory for it;
  - decoded audio peaks at 24 MB instead of 740 MB.
- **`test/lowres_bg.sh`:** when low-res copies are made (library, deck,
  settings ON/OFF, disc play only), the per-deck figures on the Audio cache
  page, the cache cleanup, disc play following the window, yellow rows
  after raising the window and before the analysis.
- **`test/remote_discplay.sh`:** a host and a controller over loopback: the
  controller sees the host's disc-play flag on a long track, never on a
  short one, and again after the host raises its window.
- **`test/device_discplay.c`:** the same check on two machines over Wi-Fi,
  by hand: `device_discplay host <music folder>` on the handheld (it raises
  its window to the largest it allows 15 s after a controller connects),
  `device_discplay controller` on a computer in the same network. Build it
  like `test/remote_discplay.sh` does, without `-DOD2_LOOPBACK_TEST`.
- **`test/seek_test.sh`:** exact seeking for MP3 (CBR, VBR, mono, 48 kHz,
  without Xing header), FLAC (44.1 and 48 kHz), WAV, AIFF, AAC-LC and ALAC;
  saved seek tables; a stop request ends a seek table scan at once; one
  temporary file per writer; the length estimate within 5 %.
- **`test/m4a_open.sh`:** opening a two-hour M4A and reading its length
  without a jump in the file for every byte of its sample table.
- **Unit and small tests:** `test/acache_test.c` (memory planning),
  `test/lowres_test.c` (codec, random access, 34.7 dB SNR, writing as it
  goes), `test/track_valid_test.c`, `test/cache_long.sh`,
  `test/acache_settings.sh`, `test/sdtest.sh`, `test/short_decode.sh`.
- AddressSanitizer and UndefinedBehaviorSanitizer runs of the long-track
  test were clean (before the later additions).

#### Measured on the R36 Ultra

Headless test mode at real-time pace, with the library analysing a folder
of eight two-hour mixes in the background unless noted.

- **One deck, 15 minutes,** the 128:38 mix *Carina Posse*, with the
  defaults of that build (15:00 window, file in RAM):
  - full length reached; jumps to 100 and 128 minutes and past the end,
    hot cues, loop and reverse; 6 late joins;
  - decoded audio at most 161 MB (545 MB for 50 minutes before); no
    out-of-memory kill;
  - the only silent blocks were the mix's own silence in its first second
    and the partial block at its end;
  - the first jump (to 50 minutes) never landed: it waited for the seek
    table, and by then its landing point lay outside what had been decoded.
    The deck kept playing without a gap. Fixed since (below).
- **Two decks, 8 minutes,** two two-hour mixes, low-res backup audio for
  both: the copies (41 and 43 MB) were made on the device; process memory
  at most about 600 MB while both mixes were analysed at once; no
  out-of-memory kill.
- **Background low-res while playing, 7 minutes** (one deck, disc play,
  *all long tracks*): the library made another mix's copy (39.6 MB) in
  253 s while the deck played and its own copy was made; two late joins of
  23 ms, one on-time low-res jump; free memory at least 328 MB; the only
  silent blocks were the mix's own silence at its start. Its first jump
  did not land either (the fault above, fixed since).
- **First jump with the fix,** library idle, 5:00 window, no seek table
  yet: the table took 4.5 s, then the jump to 3000 s landed at 3004.5 s.
- **After the merge with 1.5.7, 2 minutes:** library scan of the eight
  mixes, *Carina Posse* in RAM with a 5:00 window; the first jump (seek
  table 4.5 s) landed at target + elapsed, the next two 11.6 ms late; a
  loop from 6030 to 6040 s wrapped; the browser opened; no out-of-memory
  kill; the only silent blocks were the mix's own silence at its start.
- **Controller over Wi-Fi** (R36 as host, a Raspberry Pi 5 as controller,
  `test/device_discplay.c`): *Carina Posse* (123.5 MB, 2:08 h, before the
  analysis) arrived on the controller without the disc-play flag with the
  5:00 window; when the R36 raised its window to 22:00 (the largest it
  allowed, 682 MB free) the row turned yellow on the controller within the
  same second; a 30 s track was never flagged.
- **Low-res timing:** see the table above.
- **SD card:** 65-69 MB/s, seek 1.6-1.9 ms typical and 8-17 ms worst
  (26 MB/s and 56 ms worst while two analyses ran).

### Bluetooth output

Bluetooth headphones or a speaker as the headphone cue output, or as master,
on Linux systems with bare ALSA such as the R36 Ultra (`src/btout.c`).

- **Why it needs its own entry:** with only ALSA (no PulseAudio or
  PipeWire) Bluetooth audio goes through bluez-alsa, whose `bluealsa`
  device SDL does not list. On macOS, Windows and Linux with PulseAudio or
  PipeWire the system lists paired Bluetooth devices as ordinary outputs,
  so nothing changes there and no extra entry appears.
- **Choosing it:** Settings > AUDIO OUTPUTS offers **BLUETOOTH** after the
  other devices, for the master, the headphone cue (TWO DEVICES) or a
  deck output. It appears on Linux only, and only when bluez-alsa is
  installed (its ALSA config `20-bluealsa.conf`). The app opens it through
  SDL with `AUDIODEV=bluealsa`, set for that one call; bluealsa plays to
  the headphones that connected last.
- **Connecting and disconnecting:** SDL reports nothing for Bluetooth, so
  while BLUETOOTH is chosen the app asks `bluealsa-cli` every 3 s whether
  headphones are connected (toast "BLUETOOTH connected" / "disconnected";
  the answer at start is not a change).
  - As the headphone cue (TWO DEVICES) only the headphone output opens and
    closes, at most one try per 3 s; the master keeps playing without a
    break, and DJ vinyl and the WiFi link are not touched. When SDL drops
    the output because the headphones left, only it is closed.
  - As master or a deck output all outputs are reopened, only when the
    headphones really come or go (a master dropout is unavoidable there).
  - A settings file naming BLUETOOTH on a machine without bluez-alsa plays
    on the system default (master); a deck output says "BLUETOOTH not
    available". The 4-channel output never offers it (bluealsa is stereo).
- **No gaps: 2048-frame blocks.** The bluealsa ALSA plugin runs dry on a
  short buffer and every restart is a gap in the sound. SDL's usual block
  gave it 20 ms (two periods of 441 frames), which played cleanly or with
  gaps depending on the run. Measured on the R36 Ultra with `aplay` (15 s,
  counting the plugin's restarts): 20 ms buffer 62-69, 40-60 ms about 10,
  90 ms and more none. BLUETOOTH (master or headphones) therefore opens
  with 2048-frame periods (93 ms buffer at 44.1 kHz).
- **No gaps, part two: SBC at medium quality.** With the buffer fixed, the
  headphones still had a gap with some noise every ~3 s. A `btmon`
  recording, with the SBC stream decoded from it again, showed why:
  bluealsa's default SBC quality (bitpool 53, 328 kbit/s) got across only
  at 93 % of real time through the Bluetooth 2.0 dongle next to the R36's
  2.4 GHz Wi-Fi, so the headphones' buffer ran dry every 2-3 s. At medium
  (bitpool 35, 229 kbit/s) it was 100 % in every second and the sound was
  clean. *decks4all Bluetooth Setup* sets it with a systemd drop-in
  (`bluealsa.service.d/decks4all.conf`, `--sbc-quality=medium`).
- **The delay:** the routing page shows the whole Bluetooth delay
  ("Bluetooth: connected · delay about 320 ms") or "no device connected":
  what bluealsa reports for the headphones plus what decks4all itself
  buffers on that output (SDL's two periods and, as headphone cue, the
  cue ring: about 140 ms at 2048 frames, `engine_bt_buffer_ms()`). Whether
  that is usable is the user's call: Master / headphone sync now goes to
  +/- 400 ms on every platform, so delaying the master by the Bluetooth
  delay lines the two up (at the cost of the master lagging the controls).
- **Measured on the R36 Ultra** (Belkin BCM2045 dongle, Sony WH-1000XM4,
  SBC at 44.1 kHz): paired from Options > Bluetooth; decks4all opened the
  headphone cue on BLUETOOTH at start (master on the internal codec, TWO
  DEVICES) and played; bluealsa reported a delay of 171.3 ms. Sometimes the
  sound had gaps (the 20 ms buffer above, fixed), and after switching the
  headphones off and on the dongle stopped answering altogether (below).
- **A stuck dongle:** the BCM2045 froze on a connection attempt after the
  headphones went away: every HCI command timed out (`hci0: command 0x0405
  tx timeout` in `dmesg`), and switching Bluetooth off and on did not help,
  only unplugging. `bt-reset` (`port/decks4all/bluetooth/`) re-plugs it in software (USB
  `authorized` off and on), waits until it answers and reconnects the
  paired, trusted devices (9 s on the R36 Ultra, the headphones came back);
  `bt-watchdog.service` runs it when the kernel logs such a timeout, and the
  Bluetooth menu checks the adapter before connecting (below).
- **Switched off and on again:** the WH-1000XM4 never connects back to the
  R36 by itself. A Bluetooth trace (`btmon`) showed the R36 waiting for it
  (page scan on) and no connection request from the headphones at all, while
  the R36 calling them connected in 5 s. BlueZ's own reconnect only follows
  a lost link, not a switch-off. So `bt-watchdog` calls the wanted devices
  while Bluetooth is on and nothing is connected: every 5 s for 2 minutes
  after a disconnect, then every 30 s. Wanted are the trusted devices at
  start and whatever connects later; *Disconnect* and *Forget* in the menu
  drop a device, and the calling pauses while the menu is open (pairing).
  On the R36 Ultra the headphones were back 5-6 s after a disconnect, and
  decks4all reopened the headphone cue on its own. Pulling the dongle out
  in the middle of a set: decks4all kept playing on the master; plugged
  back in, the dongle came up and the headphones reconnected by themselves.
- **Pairing:** not in the app. On the R36 Ultra, ArkOS's Options list gets
  a Bluetooth entry, installed with Ports > *decks4all Bluetooth Setup*
  (below, [Installing on the R36 Ultra](#installing-on-the-r36-ultra)).
- **Tests:** `test/bt_reconnect.sh` also checks the 2048-frame block and
  the reported buffering; `test/bt_output.sh` (the ±400 ms range and its clamps, the
  entry only with bluez-alsa, wrapping, the 3 s watch with a stand-in
  `bluealsa-cli` in `test/fake-bluealsa-cli.sh`, no watch when BLUETOOTH is
  not chosen, not for 4 channels), `test/bt_reconnect.c` (real devices on
  SDL's dummy driver: the master opens once, the headphone output opens and
  closes with the headphones), `test/bt_test.c` (`AUDIODEV` restored, nothing opens without
  bluez-alsa, the delay line parser, the first answer is no change),
  `test/cuering_test.c` (the cue ring delays the headphones by the full
  400 ms at 44.1 and 48 kHz, 245 ms at 96 kHz, and plays again after a
  0.8 s stall).

### Stick lights

The R36 Ultra has RGB LED rings around both sticks. decks4all drives them
from the set (`src/sticklight.c`), configured in Settings > APPEARANCE >
Stick lights
(how to use it: [`CONTROLS.md`](port/decks4all/CONTROLS.md)).

- **What the hardware allows** (measured on dArkOS4Clone 20261202; the
  stock EmuELEC card has the same controller as `udt_led/led_ctrl`): one
  mode for both rings through `/sys/class/leds/joyled/mode`, from `off red
  green blue red_green green_blue blue_red red_green_blue breathing
  scrolling`. No single pixels, no brightness. A write takes about 1 ms,
  but the driver (`arkos4clone-led`) then sends the mode to the LED
  controller as a count of pulses, bit-banged on a GPIO from a work queue
  (a 7 ms start pulse, then one 1 ms pulse per step: 1 for red, 5 for blue,
  7 for white), and the controller shows the modes in between while
  counting. The timing varies: the start comes 0.5-4.5 ms after the write,
  and a gap between pulses stretched from 1 to 2.7 ms when the kernel was
  busy. On the rings this shows as changes that come late, go missing or
  pass through another colour: an 80 ms white flash twice a second, and even
  one colour change every 0.5 s (blue/white or red/green, also with the CPU
  at full speed), looked uneven. So the lights show no beat; they change
  only when the state does. The controller also drops a command now and
  then (a crossfader move showed up 3 s late, written on time per the log),
  so after each change decks4all sends the mode three more times, 100 ms
  apart; repeating the shown mode does not flicker. The
  `joy-red/green/blue` LEDs next to it do not drive the rings.
- **What they show:** the master deck, the playing deck heard most (channel
  fader times crossfader gain; a tie keeps the current one). From the top:
  a 120 ms hot cue flash, a 2 Hz blink while less than 30 s are left (at the
  current tempo; not while a loop holds the playhead, nor before the length
  is known), loop or slip, the master's playing colour (deck A or B); with
  nothing playing, "decks off" (a track loaded) or idle (nothing loaded). Each
  has OFF (ignored), BLACK, a colour, BREATHING or SCROLLING.
- **Permissions:** the mode file is root-only after every boot; the
  launcher makes it writable with `$ESUDO chmod a+w`, so decks4all itself
  needs no root. It writes only on a change (plus its three repeats), restores the earlier mode on
  quit and when the lights are switched off, and stays silent (one log
  line) if it cannot write. The launcher also notes the mode before the
  start and writes it back after decks4all ends, so a crash or a kill does
  not leave the rings lit. `OD2_LED_LOG=1` logs every change.
- **Rings dark although a deck plays:** the LED controller can get stuck. It
  happened once on the R36 Ultra: the driver took every mode and reported it
  as current, but the rings stayed dark, also when the mode file was written
  by hand. Shutting the device down with the charger and the USB hub
  unplugged, waiting about 30 s and starting it again brought them back. The
  cause is not known (the device had been in standby shortly before).
- **Tests:** `test/sticklight_test.c` (the picker: priorities, black and
  off, master and ties, blink, flash, time left),
  `test/sticklight_settings.sh` (rows, defaults, saving, the page only with
  the LED file) and `test/sticklight_run.sh` (modes written while a deck
  plays, restore at the end and on switching off, a read-only file);
  `OD2_LED_DIR` stands in for `/sys/class/leds/joyled`.

### Stick effects

Settings > CONTROLS has **Effect settings**, a page with the rows of each
stick effect (`src/fxparam.c`), and **Stick dead zone** below the four stick
action rows. The rows, choices and defaults are listed in
[CONTROLS.md](port/decks4all/CONTROLS.md#stick-fx).

- **Descriptions:** under the rows the page says what the effect does, how it
  sounds and what the less obvious settings mean.
- **Stick curve:** LINEAR, SOFT (x squared), HARD (1 - (1 - x) squared) or
  SWITCH (on above 50 % of the push, off below 40 %). FREEZE starts on SWITCH.
- **Maximum strength:** 10 to 100 % in steps of 5. A full push gives that
  much of the effect; the whole travel of the stick stays in use.
- **Dead zone:** 5 to 30 %, default 14 %, for both sticks. Until the row is
  changed, `OD2_DEADZONE` in `pad.conf` sets it.
- **Defaults:** with the settings untouched, the older effects except ROLL and
  GATE sound exactly as before (compared sample for sample with the old code).
- **ROLL and GATE without steps:** the push sets the length smoothly from 1/2
  beat down to 1/16 instead of jumping between four lengths. ROLL records half a
  beat and changes the length of the loop while it plays; GATE starts on the beat
  and then follows the stick, so it is off the grid between the beat divisions.
  **Beat length** still sets a fixed 1/2, 1/4, 1/8 or 1/16.
- **NOISE** has three new rows. **Track underneath:** at 50 or 0 % the push fades
  the track while the noise comes in. **Noise type:** WHITE, PURPLE, BROWN or
  PERLIN. **Width:** from the centre (0 %) to both sides (100 %). The defaults
  (100 %, WHITE, 0 %) sound as before.
- **FREEZE:** catches the first moment after the push and holds it as a drone
  while the push or the lock lasts. **Repeat time** (25 to 500 ms, default 100)
  sets how fast the caught sound comes round again; a change is heard at once,
  with newly caught sound. With SWITCH, its default, it
  starts at the switch point and lets go when the push falls below 40 %; with
  the other curves it starts as soon as the strength passes 4 % and lets go below
  half of the highest strength it reached. Easing the stick back less than
  that does not lower the drone.
- **SWELL:** each hit swells up behind itself, like a reversed reverb, and
  stops dead on the beat, 1/2, 1 or 2 beats later (at most 1 s; longer
  lengths are halved).
- **RESPONSE:** the track played through a room or a thing, from a WAV file. Sixteen
  files come with the app (`assets/impulses`): Spring, Metal Plate, Pipe, Tin Can,
  Large Church, three of Burst and four of Wash-Out are calculated (the church
  by `tools/make_church.py`). Air Raid Shelter, HMS Ocelot, House Cellar and Ropery
  are recordings from Chatham Historic Dockyard, from the
  [Sonic Palimpsest Impulse Response library](https://research.kent.ac.uk/sonic-palimpsest/impulse-responses/),
  © 2022 by Sonic Palimpsest team, University of Kent, licensed under
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); renamed here.
- **Your own sounds:** put WAV files into the `impulses` folder in the app's
  data folder; RESPONSE's **Sound** row lists them all. The first 4 s
  of each are used. Files you do not need can be deleted, those of the app
  too: they are copied there only once, when the folder is first made. The **Sound folder** row under it takes another folder, for
  example on a USB stick, with the folder list of the recorder. [CONTROLS.md](port/decks4all/CONTROLS.md#your-own-sounds-for-response)
  has the file rules.
- **WASH-OUT and BURST are gone:** earlier versions of this fork had them. The
  Burst and Wash-Out files give their sound with RESPONSE (Wash-Out quieter). A stick direction
  saved with one of them is RESPONSE now.
- **One of the two per deck:** of SWELL and RESPONSE only one sounds on
  a deck at a time. The newest push wins and the other fades out; a locked one
  comes back when the newest is released. All other effects combine freely, and
  the decks do not affect each other. The reason is the load on the handheld.
- **How it works:** each of the two is an impulse response, a short recording
  of how something answers a click, applied to the track by partitioned
  convolution (`src/convolve.c`): the response is cut into parts and applied by
  Fourier transform. A background thread calculates SWELL's sound and
  reads the files, so the audio never waits; until a slot's first sound is
  ready the track passes unchanged.
- **FX lock:** a locked effect follows changes of its curve and maximum.
- **Tuning by ear:** on the Effect settings page a held stick keeps sounding.
- **Echo:** with Repeats above the default 55 % it can ring out longer than the
  usual 6 s, at most 25 s.
- **Linked devices:** the curve and the maximum come from the controller that
  is pushed, the sound settings from the device that plays. An older version
  ignores FREEZE, SWELL and RESPONSE. The settings apply to
  both decks and both directions. No sound files are sent: a deck plays the
  files of the device it runs on.
- **Measured on the R36 Ultra** (effect code alone, in a small test program):
  FREEZE 1.6 % of one core, WASH-OUT (since removed) the same, the other effects 0.1 to 0.6 %.
  Inside the running app they cost more, see the next figures.
- **Measured on the R36 Ultra** (whole app, headless, two decks playing with
  key lock, share of one core): 7 % without effects and 14 % with ECHO and
  REVERB locked on both decks, both the same as the version before; 24 % with
  WASH-OUT (since removed) and FREEZE locked on both decks, about 4 % per effect. No dropouts.
- **Measured on the R36 Ultra** (SWELL, RESPONSE and the former BURST: whole app
  without display, two decks with key lock, impulses of 1 s, the longest then, processor held at
  1296 MHz; load of the audio callback, average / highest block): no impulse
  effect 3 / 5 %, two (one per deck) 30 / 62 %, four (before the
  one-per-deck rule) 55 / 90 %. With the clock left to the system, two gave
  42 / 92 %. These runs took 20 s each.
- **10 minutes on the R36 Ultra** (the same two decks, RESPONSE locked on both,
  SWELL pushed over it every 40 s, one tempo changing, the clock left to the
  system): 42 % on average, no silent gap. Single blocks took up to 110 % of
  their time. The computing itself stayed below 60 % in a separate run of two
  minutes; the rest is other programs interrupting. These tests ran without
  the sound card, so whether such a block can be heard is still open.
- **Making a sound there:** SWELL 0.06 to 0.28 s, the built-in objects 0.06 to
  0.5 s, an own file about 0.3 s (0.65 s for 96 kHz / 24 bit).
- **Files of 4 s on the R36 Ultra** (whole app without display and sound card, two
  decks with key lock, RESPONSE on both, the clock left to the system; load of
  the audio callback, average / highest block): 59 / 96 %, against 45 / 75 %
  with 1 s in the same test (11 s each). In a run of a minute, with the file changed
  four times, single blocks took up to 103 %; no silent gap.
- **Still to do:** judging the effects by ear, trying them by hand on the R36
  Ultra, trying touch on the Effect settings page, trying it with linked
  devices, Windows and macOS builds with SWELL and RESPONSE.
- **Tests:** `test/fxparam_test.c` (the rows, choices, defaults and saving),
  `test/fx_test.c` (the same sound as before, every setting audible, ROLL and
  GATE without steps, FREEZE and the impulse effects), `test/stick_curve.sh` (curve, maximum and
  dead zone from the stick to the effect), `test/fx_page.sh` (the Effect
  settings page, the dead zone row and the own files, read back from
  `settings.conf`). For SWELL and RESPONSE: `make convolve-test` (against
  a direct calculation), `make impulse-test` (the sounds, loudness and WAV
  files), `make impbank-test` (the background thread and the folder),
  `test/impulse_render.sh` (offline renders), and `make convolve-bench` /
  `make convolve-bench-arm` for the computing time.

### Recording the set

Settings > AUDIO OUTPUTS records the master output, after the limiter and
without the headphone cue. It is off until **Master output recording** is
switched on there. Rows, button and file names:
[CONTROLS.md](port/decks4all/CONTROLS.md#recording-the-set-settings--audio-outputs).

- **Never in the way of the audio:** the audio callback only copies samples
  into a ring in memory (about 22 s at 48 kHz). A low-priority thread
  encodes and writes. If the card stalls for longer, the lost part becomes silence of the
  same length, so the file stays in time.
- **Safe on trouble:** the file is synced every 5 s. After a write error or
  when the directory is gone, the recording goes on in RECORDINGS in the
  music folder. Files over 4 GB (WAV, after about 6 h) are split into parts.
- **Encoders:** LAME 3.100 and libFLAC 1.5.0 are bundled as source and are in
  the common file list, so every platform gets them without extra libraries.
- **Tests:** `make record-test` (WAV and FLAC bit-exact, lengths, resampler,
  limits, write errors, a stalled card), `test/record.sh` (the whole app: the
  file is the master output), `test/record_settings.sh` (rows, chooser, name,
  button).

Measured on the R36 Ultra:

- **One hour of MP3 320** with two two-hour mixes playing, ended by the 1 h
  limit: the file is 3600.0 s long. The recording thread took 13 % of one
  core; everything together 41 % of one of the four.
- **Each format for 9 s**, also at 48 kHz: about 5 % of one core for FLAC.
  At the clock the system chooses by itself (not started from the Ports
  menu), MP3 took about 30 %.

### USB sticks and a Samba share

Ports > **decks4all Drives Setup** installs both (`port/decks4all/drives/`,
`setup.sh install | uninstall | status`). For ArkOS-style Debian systems.

- **USB sticks** appear in `/media` under their label. systemd mounts a stick
  when something opens its folder and unmounts it 3 s after the last use, so
  an idle stick can be pulled out without ejecting. FAT, exFAT, NTFS and
  ext4; SD cards are left alone.
- **Samba share:** Options > Mount remote Samba share (server, share, folder, user,
  connect at start) mounts it read-only at `/media/samba`. The kernel has no CIFS
  support, so it uses rclone (Debian package, 14 MB, installed from the network).
  A password is stored in `/etc/decks4all/samba.conf`, readable by root only.
- decks4all lists both at the top of the music folder and notices within
  about 2 s when one comes or goes.
- Tracks on the share are not analysed in the background, only when they are
  loaded: a share that stops answering would otherwise hold up every change of
  folder. Before a folder there is opened, decks4all checks for up to 3 s
  that it answers.

Tested on the R36 Ultra with a FAT32 stick on the USB hub: idle unmount, the
stick marked clean, ten quick replugs and one removal during a read
(simulated by switching the USB port's device off, not by hand), recording
to it. exFAT, NTFS and ext4 with disk images. The share with a Raspberry
Pi's guest share: same checksums, writing refused, reading goes on after a 35 s outage;
375 KB/s over the built-in Wi-Fi, so a 10 MB track takes about half a minute.
Not tested: pulling a stick by hand, a restart with a stick plugged in, a
share with a password.

### Analysis limit

Settings > LIBRARY > **Analysis limit** (default 500 tracks per folder). Above
it, decks4all estimates the space the analysis needs. If the card would keep
less than 500 MB, the folder is not analysed in the background, a message
says so for 5 s, and only loaded tracks are analysed
(`test/analysis_limit.sh`).

### System time

Settings > ADVANCED > System time shows the clock; on a handheld it opens a
page that sets it. The clock names recordings by date and dates the files.

- **Automatic (internet)** switches systemd's time service on or off. While it
  is on and online, a time set by hand would be corrected at once, so the page
  says so instead of setting it.
- **Setting it** needs root: the app runs itself through `sudo -n` with
  `--set-clock SECONDS`, which sets the system clock and the clock chip
  (`/dev/rtc0`). The time zone is not changed. On a computer the row only
  shows the time.
- **Tests:** `test/clock_settings.sh` (with a stand-in for the system). On the
  R36 Ultra, `--set-clock` moved clock and chip by 90 s and back. Whether the
  chip keeps the time with an empty battery is not tested.

### M4A playback: AAC and Apple Lossless

- **Container:** MP4/M4A demuxed with [minimp4](https://github.com/lieff/minimp4)
  (CC0). Behind the existing `decoder_open()` / `decoder_read()` interface in
  `src/track.c` (`src/m4a.c`), so the browser, analysis, stems and rekordbox
  import handle `.m4a` like any other format.
- **AAC:** [FAAD2](https://github.com/knik0/faad2) 2.11.4 (GPL-2.0-or-later),
  built as plain sources in the normal one-line compile (`faad_config.h`
  replaces CMake's generated `config.h`). Supports AAC-LC, HE-AAC (SBR) and
  HE-AACv2 (PS). The first access unit is decoded on open, because only it
  gives the effective output rate and channel count (SBR doubles the rate,
  PS turns mono into stereo).
- **ALAC:** Apple's reference decoder ([macosforge/alac](https://github.com/macosforge/alac)
  `c38887c`, Apache-2.0); `ALACDecoder.cpp` is ported to C as
  `third_party/alac/alac_dec.c`. minimp4 does not expose the codec setup, so
  the `ALACSpecificConfig` is read from `moov/trak/mdia/minf/stbl/stsd/alac`,
  including QuickTime sound description v1/v2 offsets. 16, 20, 24 and 32-bit
  sources are reduced to 16 bits by keeping the top 16 bits.
- **Channels:** mono plays on both outputs. 3 to 8 channels are downmixed to
  stereo in the codec's channel order: centre and surrounds at -3 dB, LFE
  discarded, normalised so the mix cannot clip.
- **Metadata:** iTunes tags `©nam`, `©ART` and `----:initialkey`, and the
  `covr` picture, read from `moov/udta/meta/ilst` with a bounded box walker.
- **Verification:**
  - AAC against ffmpeg's decoder: 50 to 62 dB SNR (mono and stereo at
    22.05, 44.1 and 48 kHz), identical length, no offset.
  - ALAC 16-bit, 24-bit and mono: bit-exact against the source PCM. 5.1
    downmix within 0.5 LSB of the reference mix.

### Decoder hardening

- **Bounds checks in the ALAC decoder:** the adaptive Golomb reader is bounded
  by the bits actually left in the frame. Partial frames longer than
  `frameLength` are rejected, and so are skips or uncompressed frames that
  would read past the buffer. The config is parsed byte by byte (the
  original struct cast plus `EndianPortable` mis-detects endianness on ARM).
  Frame buffers carry 64 bytes of zero padding for the bit reader's
  read-ahead.
- **Defined integer arithmetic:** Apple's predictor (`dp_dec.c`) and
  unmixing (`matrix_dec.c`) relied on signed 32-bit overflow and on
  left-shifting negative values, both undefined in C. They now compute
  through `uint32_t` (`third_party/alac/alac_wrap.h`). That keeps the
  two's-complement wraparound the encoder assumes, so valid streams decode
  byte-identically. Out-of-range shift amounts (`chanBits`, `mixBits`,
  `denshift`) are rejected.
- **Fuzzing:** 304 mutated AAC/ALAC files (random byte damage, truncation,
  corrupted `stsd`, corrupted box sizes in `moov`), run under
  AddressSanitizer and UndefinedBehaviorSanitizer with shift checks
  enabled: 94 decode, 210 are rejected, and the sanitizers report nothing.

### Damaged-file detection

- **Criteria:** after decoding to the end, a track is marked damaged if any
  of these holds:
  - it does not open, or yields no audio;
  - the M4A decoder hit unreadable or undecodable access units
    (`m4a_bad_frames()`);
  - a FLAC stream ends before the length in its `STREAMINFO`.
- **In the browser:** damaged rows are drawn on a red background with a
  **DAMAGED** tag; the selection bar is tinted red on a damaged row.
- **Storage:** the result is kept in `<cache>/<hash>.chk`, next to the
  analysis cache, so the analysis cache format and version are unchanged.
  Both the background analysis and deck loading update it. Tracks analysed
  before the check existed are decoded once in the background (no
  re-analysis).
- **Limits:**
  - MP3 is only flagged when it does not open: dr_mp3 resynchronises
    silently and the format has no reliable length to compare against.
  - A truncated WAV is a valid shorter file to dr_wav (it fits the data
    chunk to the file size), so it is not flagged.
  - Bit errors inside otherwise well-formed ALAC frames cannot be detected:
    the format has no checksum. 9 of the 304 mutated files decode without
    any reported error, because their damage is either outside the audio
    data or not detectable.

### Headphone/master cue sync on a second output

- **The problem:** upstream feeds the headphone device from the master
  callback through a plain FIFO. The two devices run on separate clocks
  (rk817 codec vs. USB DAC, about 500 ppm apart on the test unit). With
  bursty USB callbacks on top, the cue latency wandered between about 40
  and 130 ms, and the FIFO underran when the USB clock ran fast.

- **The cue ring** (`src/cuering.c`, single writer, single reader, lock-free)
  holds the fill at a small, constant target:

  - The fill is measured on a jitter-free basis (the last pushed block is
    treated as arriving continuously over one block period) and smoothed
    over 2 s.
  - A PI controller (full correction at 50 ms error, 10 s integral time)
    sets the reader's resampling ratio within ±0.5 %. The integral term
    learns the clock drift. Interpolation is 4-point Catmull-Rom.
  - The target is one reader block plus a learned safety depth: how far the
    instantaneous spare dips below the smoothed fill, starting at 10 ms and
    grow-only, plus 2 ms per underrun. Because it never shrinks, the latency
    stays fixed for the session and a sync offset, once set, stays valid.
    It is capped at an eighth of the ring (about 85 ms at 48 kHz): a long
    stall of the master drains the ring while the smoothed fill lags, and
    with a large headphone delay the learned "dip" would otherwise push the
    target past the ring, so the headphones never restarted.
  - The headphone device opens with 256-frame blocks; the master keeps its
    period. That cuts the USB DAC's own buffering from 52 to 19 ms.

- **Master / cue timing offset** (Settings > CUE & HEADPHONES): delays the master
  or the headphones by up to +/- 400 ms in 2 ms steps (150 ms before the
  Bluetooth output: wireless headphones lag far more than a USB DAC).

  - The master is delayed through a 32768-frame history buffer.
  - The headphones are delayed by moving the ring's read position, by up
    to three quarters of the ring: the full 400 ms at 44.1 and 48 kHz,
    about 245 ms on a 96 kHz device (the master at most about 256 ms there).
  - Each change is crossfaded over one block (6 to 21 ms), with no ramp and
    no dropout.
  - Config keys: `hp_sync_ms` (> 0 delays the master, < 0 the headphones)
    and `cue_buffer_ms` (extra safety margin, default 3 ms).

- **Status line:** the routing screen shows the ring fill, the current
  resampling deviation in ppm and the dropout count.

- **Measured on the R36 Ultra** (master on the internal rk817 codec with
  940-frame periods; headphones on an unbranded 5€ USB-C to 3.5 mm headphone
  adapter, which reports itself as `KM_B2 Audio` and runs at
  48 kHz internally):

  - the ring settles at 18.9 ms;
  - 0 dropouts and 0 resyncs over a 5-minute run;
  - settled to within 1 ms of target after about 20 s.

  Matched by ear, the best alignment was **DELAY MASTER 10 ms**. With that
  setting, master/cue alignment held without audible drift or dropouts in
  use, first on upstream 1.43 with these changes applied. The required value depends on
  the DAC and has to be set per setup.

- **Upstream's split-deck modes:**

  - **DECK TWO** (deck B on the second device) uses the same ring, so deck
    B gets the same short, fixed latency.
  - The sync setting applies only in **TWO DEVICES**, the mode whose menu
    shows it. Deck outputs are never delayed silently.

- **Headphone level** in 1 % steps (was 5): a USB DAC set to 100 % by
  ArkOS or after a replug is loud, and the level is how it gets turned down.
  Held LEFT/RIGHT keeps going after 500 ms, one step every 100 ms, on a
  fixed schedule so the pace does not depend on the frame rate
  (`test/cue_level.sh`).

- **Unplugging and plugging back in** (found on the R36 Ultra with a
  KM-HIFI-384KHZ DAC as headphone cue): the headphones stayed silent after
  a replug until the device was picked again in Settings, and the name
  gained a "(2)", then "(3)".

  - **Renumbered names:** SDL lists a device that comes back as a new one,
    "KM-HIFI-384KHZ, USB Audio (2)", and the saved name no longer matched.
    Saved names now find the device without SDL's " (N)" (an exact name
    still wins, so two identical DACs stay apart; `src/audiodev.c`).
  - **No event at all:** after a replug within about 2 s SDL sent no
    "added" event. While a chosen output is missing, decks4all now looks
    for it in SDL's device list every 2 s and opens it when it is back.
  - **Only the headphones close:** unplugging the headphone device (TWO
    DEVICES) used to reopen every output, a dropout on the master too; now
    only the headphone output closes and the master keeps playing.
  - **Silent after the replug:** the DAC comes back at its own default
    volume, -52.5 dB on the KM-HIFI-384KHZ. ArkOS's DAC helper
    (`checknswitchforusbdac.sh`) sets a new DAC to 100 % only while no game
    runs: `perfmax` removes the `~/.asoundrc` it reads. So a USB card that
    comes back during a set is set to 100 % by decks4all (`amixer`, the
    card's playback controls; only for the device that came back, never at
    start; the level is then decks4all's own headphone level).

## Installing on the R36 Ultra

This is the only configuration the fork has been tested on. Every
command below runs on the device over SSH (user `ark`) unless stated
otherwise.

### 1. Operating system

- **Image:** the community mainline-kernel build of dArkOS4Clone,
  [cliobrando/arkos4clone release 20261202](https://github.com/cliobrando/arkos4clone/releases/tag/20261202).
  This is a pre-release for the R36 Ultra only: Linux 7.3.7 with the
  ROCKNIX RK3326 patches, Debian 13 userland, F2FS root, exFAT game
  partition mounted at `/roms`, ALSA (no PulseAudio), RK915 Wi-Fi and
  PortMaster preinstalled.
- **Bluetooth with a USB dongle:** the RK915 is a Wi-Fi-only chip and the
  R36 Ultra has no other radio. The image ships BlueZ 5.82 and the `btusb`
  and `btrtl` drivers with Realtek firmware (an RTL8761BU stick, USB ID
  `0bda:a729`, works); a Belkin stick (Broadcom BCM2045, Bluetooth 2.0, no Low Energy)
  on the OTG port was detected and scanned. ArkOS has no pairing menu
  (EmulationStation only has "Show Bluetooth icon", RetroArch is built
  without a Bluetooth driver); this fork adds one, installed from the
  decks4all package:
  - **Ports > decks4all Bluetooth Setup** (`port/decks4all Bluetooth
    Setup.sh`, which runs `decks4all/bluetooth/setup.sh`): a gamepad
    dialog, *Install* (*Update* when installed), *Uninstall*, *Exit*. It
    installs bluez-alsa, the Options > Bluetooth menu, `bt-reset` and
    `bt-watchdog.service`, then restarts EmulationStation so the menu
    appears. Run it again after updating decks4all to update the scripts.
    From a shell: `bash /roms/ports/decks4all/bluetooth/setup.sh
    install|uninstall|status` (no restart; the log is `setup.log` next to
    it). It refuses, changing nothing, on systems without Debian's apt,
    systemd, passwordless sudo and the ArkOS Options folder `/opt/system`
    (ROCKNIX and others have Bluetooth audio of their own).
  - **bluez-alsa** (A2DP, SBC at medium quality, see
    [Bluetooth output](#bluetooth-output); ALSA device `bluealsa`; its
    services start with Bluetooth): the image lacks only three Debian 13 packages
    (`bluez-alsa-utils`, `libasound2-plugin-bluez`, `libspandsp2t64`,
    480 KB), so the package carries them in `decks4all/bluetooth/debs/`
    and the setup installs them without network. `make port` downloads
    them from Debian and checks them against `port/bt-debs.sha256`. Where
    they do not fit (another Debian), apt fetches bluez-alsa over Wi-Fi.
    *Uninstall* purges them again (their config `20-bluealsa.conf` is what
    makes decks4all offer BLUETOOTH). Tested on the R36 Ultra: uninstall,
    then install with every download blocked (35 s), Bluetooth working
    afterwards.
  - **Options > Bluetooth** (`Bluetooth.sh`): a gamepad
    menu (A = select, SELECT = back): Bluetooth on/off (also at boot; off
    by default), *Search and pair* (20 s search with the headphones in
    pairing mode, then pair, trust and connect, no PIN), *Paired devices*
    (connect, disconnect, forget), *Status* and *Reset the adapter*. Before
    switching on, searching and connecting it checks that the adapter
    answers and resets it if not (a failed connect on a stuck adapter is
    tried once more after the reset). EmulationStation leaves the
    console in graphics mode, where `dialog` draws into a hidden layer (a
    black screen), so the menu and the setup switch tty1 to text mode while
    they run and back to graphics mode on exit.
  - **bt-reset and bt-watchdog** (see [Bluetooth output](#bluetooth-output)):
    the watchdog resets a stuck adapter and calls known headphones back
    while none are connected; `sudo bt-reset` resets by hand, `bt-reset
    check` tells whether the adapter answers.
  - In decks4all pick **BLUETOOTH** in Settings > AUDIO OUTPUTS (see
    [Bluetooth output](#bluetooth-output)). The delay (typically 150-250 ms
    with SBC) makes it a poor cueing output unless the master is delayed to
    match.
- **Download:** three 7-Zip parts, `dArkOS4Clone-20261202.img.xz.7z.001`
  to `.003` (about 4.2 GB in total). Extract them with 7-Zip into
  `dArkOS4Clone-20261202.img.xz` and write that to a microSD card with
  balenaEtcher or Raspberry Pi Imager, or with
  `xzcat dArkOS4Clone-20261202.img.xz | sudo dd of=/dev/sdX bs=4M conv=fsync`.
- **Device tree:** the boot partition must load `rk3326-r36ultra-linux.dtb`
  (check `boot.ini`). If it does not, run the DTB selector included on the
  boot partition (`dtb_selector_win32.exe`, `dtb_selector_macos`,
  `dtb_selector_linuxarm` / `_linux32`) and choose **R36 Ultra**. Do not
  use the R36 Ultra X or R36 Max 2 entries: those are different devices.
- **First boot:** the card expands its partitions on its own. Join a Wi-Fi
  network (2.4 GHz only). SSH runs as the systemd service `ssh` (user
  `ark`). If it is not reachable, enable it in EmulationStation under
  **Options > Enable Remote Services**. **Options > Samba Toggle** shares the
  card over SMB. Installing an SSH key (`ssh-copy-id ark@<ip>`) is
  recommended.

### 2. decks4all

- **Build** on a Linux host with `aarch64-linux-gnu-gcc` (or `zig`):
  `make port`. It produces `dist/decks4all-1.6.3-PortMaster.zip`. The
  upstream releases linked further down do **not** contain the features
  that are [only in this fork](#specific-features-of-this-fork).
- **Install:** extract the ZIP into `/roms/ports/` (over SSH/SFTP, Samba, or
  with the card in a card reader), so that `/roms/ports/decks4all.sh` and
  `/roms/ports/decks4all/` exist. To update only the binary, replace
  `/roms/ports/decks4all/decks4all.aarch64`.
- **Music:** goes into `/roms/music`. The entry appears under **Ports**
  after EmulationStation reloads its game lists (or after a reboot).

### 3. USB audio fix (required for two-device output)

- **The problem:** the image's udev rule `/etc/udev/rules.d/20-usb-alsa.rules`
  creates a marker symlink `/dev/snd/controlC7 -> controlC<n>` for any USB
  sound card. `/usr/local/bin/checknswitchforusbdac.sh`, started from
  root's crontab at `@reboot`, polls that marker to switch the ALSA default
  to the DAC.

- **Why it breaks two-device output:** ALSA enumerates `controlC0..31`, so
  it finds the USB card twice, and `aplay -L` lists every USB PCM twice.
  SDL2's ALSA hotplug poll then reports a "new" device every few seconds,
  named `… (3)`, `(4)` and so on. Saved device names stop matching, and the
  master and the cue can end up on the same card. (A replug numbers a
  device again too; decks4all copes with that, see *Unplugging and plugging
  back in* above.)

- **The fix:** rename the marker to a name ALSA does not scan. The DAC
  auto-switch keeps working.

  ```bash
  sudo cp /etc/udev/rules.d/20-usb-alsa.rules /etc/udev/20-usb-alsa.rules.orig
  sudo cp /usr/local/bin/checknswitchforusbdac.sh /usr/local/bin/.checknswitchforusbdac.sh.orig
  sudo sed -i 's|snd/controlC7|snd/usbdac|' /etc/udev/rules.d/20-usb-alsa.rules
  sudo sed -i 's|/dev/snd/controlC7|/dev/snd/usbdac|g' /usr/local/bin/checknswitchforusbdac.sh
  sync && sudo reboot
  ```

- **Check:** after the reboot, `ls -l /dev/snd` shows `usbdac -> controlC1`
  and no `controlC7`, and `aplay -L` lists the DAC once. An update of the
  OS image may restore the original files; reapply the fix if the
  duplicates come back.

### 4. Two-device routing

In decks4all, open **Settings > AUDIO OUTPUTS** (levels and timing are in the
next tab, **CUE & HEADPHONES**):

1. **Output mode:** TWO DEVICES.
2. **Master output:** the internal codec,
   `rk817_int, ff070000.i2s-rk817-hifi rk817-hifi-0`.
3. **Headphone cue output:** the USB DAC (on the test unit an unbranded
   USB-C headphone adapter, listed as `KM_B2 Audio, USB Audio`). Any
   USB Audio Class adapter should work the same way, but only this one has
   been tested.
4. **Master / headphone sync:** start at DELAY MASTER 2 ms and adjust by
   ear until a track playing on both outputs shows no echo.

The status line underneath should read about 19 ms buffer, a drift of a
few hundred ppm, and 0 dropouts. If you run decks4all over SSH outside
EmulationStation, stop it first (`sudo systemctl stop emulationstation`):
in its menus it keeps the internal codec's PCM device open.

### 5. USB hub on the OTG port

The OTG port takes a USB hub, so several devices can be connected at once.

- **Tested:** a USB 2.0 hub with a VIA Labs chip (`2109:2813`) carrying two
  KM-HIFI-384KHZ audio interfaces (`06cb:1594`) and a Realtek RTL8761BU
  Bluetooth stick (`0bda:a729`). decks4all played through both interfaces
  and over Bluetooth. Both interfaces also played silence at 44.1 kHz for
  25 s during a Bluetooth scan without an underrun, and all three devices
  came back after a short standby. After a restart with everything connected
  they were there about 3 s after the kernel started, without USB errors,
  and the paired Bluetooth device connected by itself.
- **Not working:** a Selore SEUC4308 (USB-C hub with 10 Gbit/s USB, video and
  100 W charging pass-through). The port saw it for a moment, then it was
  gone. The cause is not known. A plain USB 2.0 hub is the better choice.
- **Keep hubs awake:** the kernel suspends an empty hub, and on this port
  devices plugged into it then go unnoticed. This udev rule prevents that:

  ```bash
  echo 'ACTION=="add|change", SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ATTR{bDeviceClass}=="09", TEST=="power/control", ATTR{power/control}="on"' | sudo tee /etc/udev/rules.d/90-usb-hub-awake.rules
  sudo udevadm control --reload
  sudo udevadm trigger --action=add --subsystem-match=usb
  ```

  The rule is applied at every start (checked after a restart; plugging a
  device into an empty hub after a restart has not been tried). Without it,
  plug the devices into the hub before connecting the hub. A new OS image
  needs the rule again.
- **Two interfaces of the same model** have the same name except for the
  "(2)" SDL adds, so they can swap places after a restart or a replug:
  check which one is the master. decks4all ignores that number when it looks
  for an output that came back, so with two of the same model it may pick
  the wrong one or not reopen it (from the code, not tested).

## What it does

- **Decks and analysis:**
  - Two decks playing MP3, FLAC, WAV, AIFF and M4A (AAC and Apple Lossless).
  - Each track is analysed once (BPM from 60 to 260, beat grid, auto cue, key, loudness) and the result is cached.
  - Scrolling 3-band waveforms are drawn at each deck's tempo, so synced beats line up across the screen.
  - Each deck also shows an overview of the whole track.
- **Sync and tempo:**
  - SYNC uses a phase-locked loop.
  - Key lock uses a WSOLA time-stretch, with NEON on ARM.
  - Cue, loops and beat jumps are quantized; PLAY can be quantized too (optional).
- **CDJ controls:** CDJ-style CUE, loops (x2 / ÷2), beat jump, and pitch ranges ±6 / ±10 / ±16 / WIDE.
- **Stick FX**, set per deck and per direction:
  - low-pass and high-pass (both go all the way to silence)
  - beat-synced echo and roll
  - reverb, gate, crush, flanger, noise
  - freeze
  - swell and response (response also plays your own WAV files)

  There are fourteen effects in all. Their settings are under Settings >
  CONTROLS: an Effect settings page per effect, stick curves, maximum strength
  and dead zone.
- **3-band isolator EQ per deck**, for DJ controllers:
  - Linkwitz-Riley crossovers at 250 Hz and 2.5 kHz
  - full kill, up to +6 dB, no clicks
  - it isn't on the gamepad by default; map it to buttons or MIDI
- **Stems:** tracks split on a computer (Demucs, UVR, Logic ...) play as vocals, drums, bass and other; mute them with START held or ride them with MIDI faders. Stem lanes in the waveform, stem faders on the mixer; stems are lined up with the track automatically. Built to fit in 1 GB of RAM.
- **Auto-gain:** every track is levelled to a loudness target (-14 LUFS by default) from its loudest parts; manual GAIN per deck (remembered per track) and a master gain, both also automatic; everything in Settings > GAIN & SAFETY.
- **Keys:** detected key shown as Camelot and note name (8A · A min).
- **Mixer:** mixer mode to ride both decks' EQ and faders on the sticks (Double Deck); HPF lock, FX lock and backspin (stick + SELECT), five crossfader curves; three skins (REGULAR, DESKTOP 95, FRUTIGER AERO) with 17 colour palettes and 8 waveform colour sets, chosen separately.
- **Beat grid editor** for each track: bar count, offset, BPM, metronome and a drift check.
- **Folder browser:** browse the whole storage (other SD cards, USB sticks, any disk); sort by name, artist, BPM, key, length or not-played; tracks played in this set are ticked; damaged files are marked red; BPM range per folder.
- **Button & MIDI mapping:** three pad layers (plain, hold SELECT, hold START), a fourth on handhelds with an FN key (hold FN), and MIDI learn. MIDI works on Linux, Windows and macOS.
- **Audio routing:**
  - stereo, split cue, a 4-channel interface, or two devices
  - per-deck headphone cue, and the headphones play the master while no cue is on (optional)
  - two devices: the headphones keep a short, constant delay (about 19 ms on the R36 Ultra with a USB DAC), and Master / headphone sync lines the two outputs up
  - devices can be plugged in and out while playing
- **Any screen size:** 720x720 is the reference, and other screens get the same layout fitted to them. Settings > DECKS hides the hint lines, EQ bars or stem faders for more waveform room.
- **Dual-screen desktop workspace:** use Settings > DECKS > Double screen to choose twin decks or a deck with browser/grid editor. The dual-screen options keep the mixer placement configurable on either display.
- **Light on the handheld:**
  - idle and deep-idle frame throttling
  - batched text rendering and cached waveform textures
  - streaming decode, so playback starts right away

## Get it running

The links below lead to **upstream** releases, which do not contain this
fork's features. For the R36 Ultra, build from source; see
[Installing on the R36 Ultra](#installing-on-the-r36-ultra).

The [release archive](https://github.com/kimschultzdev/decks4all/releases) contains published versions. For a local 1.6.3 build, use the matching files in the release folder.

| Platform | Package | How to start |
|---|---|---|
| Handheld | PortMaster ZIP | Extract into `roms/ports/` |
| Mac | macOS universal, arm64 or x86_64 ZIP | Open decks4all.app. The universal app supports Intel and Apple Silicon on macOS 11 or later. Builds are ad hoc signed and unnotarized. |
| Windows x64 | Windows ZIP | Extract and run decks4all.exe |
| Linux x86_64 | Linux tar.gz | Extract and run decks4all.sh with SDL2 installed |
| Android | Debug APK | Install on arm64-v8a or x86_64 |
| iPhone | Development build | Use a provisioned device or [sign in Xcode](platform/ios/README.md) |
| Source | Source ZIP or tar.gz | See [build instructions](docs/BUILDING.md) |

On EmuELEC-based firmware (the stock system of the R36 Ultra X, for one) the
Ports menu lists launchers from their own folder: keep the `decks4all` folder
in `roms/ports/` and put `decks4all.sh` in `roms/ports_scripts/`.

How to play: [`port/decks4all/CONTROLS.md`](port/decks4all/CONTROLS.md).

## For developers

| Document                                       | What it covers                                                                                                      |
| ---------------------------------------------- | ------------------------------------------------------------------------------------------------------------------- |
| [`docs/BUILDING.md`](docs/BUILDING.md)         | every platform's build, step by step                                                                                |
| [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) | source map, threads, audio path, screen layout, platform layer, how to add actions / settings / skins / FX, testing |
| [`docs/CHANGELOG.md`](docs/CHANGELOG.md)       | what changed                                                                                                        |
| [`docs/GOAL_STATUS.md`](docs/GOAL_STATUS.md)   | implementation audit and remaining hardware validation                                                              |
| [`THIRD_PARTY.md`](THIRD_PARTY.md)             | libraries, fonts and their licences                                                                                 |
| [`CONTRIBUTING.md`](CONTRIBUTING.md)           | reporting bugs, sending changes                                                                                     |

Quick start:

    sudo apt install build-essential libsdl2-dev
    make host && ./build/decks4all.host ~/Music

`make checks` runs every test. Two upstream tests need a note: on a
machine with a decimal-comma locale (for example German), run them with
`LC_ALL=C`, or `test/touch.sh` fails because its awk reads `10.230` as 10;
and `test/features.sh` fails on upstream as well since `2dc1fc8`, because
its key-shift position check expects 8.0 s while the tone track now starts
at its first beat (0.27 s). The pitch checks after it pass when run by
hand.

## Licence

decks4all is free software: you can redistribute it and/or modify it under
the terms of the **GNU General Public License version 3** (or any later
version) as published by the Free Software Foundation. See [`LICENSE`](LICENSE).
It comes with no warranty.

Copyright (C) 2026 Kim Schultz · [@kimschultz.jpg](https://instagram.com/kimschultz.jpg) · [kimschultz.com.br](https://kimschultz.com.br)

The third-party parts keep their own licences (all compatible with the GPL);
they are listed in [`THIRD_PARTY.md`](THIRD_PARTY.md) and in the app under
Settings > Credits.
