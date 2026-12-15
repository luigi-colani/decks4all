# decks4all 1.43 enhanced features fork (R36 ULTRA tested)

A single- or double-deck DJ player written in C11 on SDL2.

> **This is a fork of [kimschultzdev/decks4all](https://github.com/kimschultzdev/decks4all),
> based on upstream 1.43 (commit `bcfd16a`).** It adds M4A (AAC and Apple
> Lossless) playback, hardened decoding, damaged-file detection and a
> drift-compensated headphone cue for two-device output; see
> [Specific features of this fork](#specific-features-of-this-fork).
>
> **Tested only on the Anbernic R36 Ultra**, running the arkos4clone 20261202
> test image (Linux 7.3.7); see [Installing on the R36 Ultra](#installing-on-the-r36-ultra).
> The fork has only been built for and tested on that device (aarch64). The
> other upstream targets (other handhelds, desktops, Android) have not been
> built or tested with the fork's changes.

See [setup and controls](port/decks4all/CONTROLS.md) for two-player
WiFi control/library sync, beat master handoff, reference waveform, DVS and XML import.
[release notes](docs/CHANGELOG.md) and the [goal status audit](docs/GOAL_STATUS.md)
include compatibility and test limits.
Use a trusted private LAN. Control and library metadata are unencrypted; audio always stays local.
Build Android on Apple Silicon with `make android-tools` followed by
`make android`. Both ABIs use the same engine and SDL2. See
[Android packaging](platform/android/README.md).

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

Problems with the features listed under
[Specific features of this fork](#specific-features-of-this-fork) come from
this fork, not from upstream: please report them on this fork's issue
tracker instead of to the author of decks4all.

## Specific features of this fork

The fork's code changes sit on top of upstream 1.43; each commit message
records its own test results. [`THIRD_PARTY.md`](THIRD_PARTY.md) documents every
change made to the vendored libraries.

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
  - The headphone device opens with 256-frame blocks; the master keeps its
    period. That cuts the USB DAC's own buffering from 52 to 19 ms.

- **Master / headphone sync** (Settings > Audio routing): delays the master
  or the headphones by up to +/- 150 ms in 2 ms steps.

  - The master is delayed through a 32768-frame history buffer.
  - The headphones are delayed by moving the ring's read position.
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
  use on upstream 1.43 with all fork changes. The required value depends on
  the DAC and has to be set per setup.

- **Upstream's split-deck modes:**

  - **DECK TWO** (deck B on the second device) uses the same ring, so deck
    B gets the same short, fixed latency.
  - The sync setting applies only in **TWO DEVICES**, the mode whose menu
    shows it. Deck outputs are never delayed silently.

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
  `make port`. It produces `dist/decks4all-1.43-PortMaster.zip`. The
  upstream download links further down are upstream builds and do **not**
  contain this fork's changes.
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
  master and the cue can end up on the same card.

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

In decks4all, open **Settings > Audio routing & headphone cue**:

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

## What Decks4All does

- **Decks and analysis:**
  - Two decks playing MP3, FLAC, WAV, AIFF and M4A (AAC and Apple Lossless; M4A is added by this fork).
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
- **3-band isolator EQ per deck**, for DJ controllers:
  - Linkwitz-Riley crossovers at 250 Hz and 2.5 kHz
  - full kill, up to +6 dB, no clicks
  - it isn't on the gamepad by default; map it to buttons or MIDI
- **Stems:** tracks split on a computer (Demucs, UVR, Logic ...) play as vocals, drums, bass and other; mute them with START held or ride them with MIDI faders. Stem lanes in the waveform, stem faders on the mixer; stems are lined up with the track automatically. Built to fit in 1 GB of RAM.
- **Auto-gain:** every track is levelled to a loudness target (-14 LUFS by default) from its loudest parts; manual GAIN per deck (remembered per track) and a master gain, both also automatic; everything in Settings > Gain & loudness.
- **Keys:** detected key shown as Camelot and note name (8A · A min).
- **Mixer:** HPF lock, FX lock and backspin (stick + SELECT), five crossfader curves; three skins (REGULAR, DESKTOP 95, FRUTIGER AERO) with 17 colour palettes and 8 waveform colour sets, chosen separately.
- **Beat grid editor** for each track: bar count, offset, BPM, metronome and a drift check.
- **Folder browser:** browse the whole storage (other SD cards, USB sticks, any disk); sort by name, artist, BPM, key, length or not-played; tracks played in this set are ticked; damaged files are marked red (fork); BPM range per folder.
- **Button & MIDI mapping:** three pad layers (plain, hold SELECT, hold START) and MIDI learn. MIDI works on Linux, Windows and macOS.
- **Audio routing:**
  - stereo, split cue, a 4-channel interface, or two devices
  - per-deck headphone cue, and the headphones play the master while no cue is on (optional)
  - two devices: the headphone cue is drift-compensated with a short, fixed latency, and Master / headphone sync aligns the outputs (fork; see [above](#headphone-cue-on-a-second-device-two-devices))
  - devices can be plugged in and out while playing
- **Any screen size:** 720x720 is the reference, and other screens get the same layout fitted to them. Settings > Layout hides the hint lines, EQ bars or stem faders for more waveform room.
- **Dual-screen desktop workspace:** use Settings > Layout > Double screen to choose twin decks or a deck with browser/grid editor. The dual-screen options keep the mixer placement configurable on either display.
- **Light on the handheld:**
  - idle and deep-idle frame throttling
  - batched text rendering and cached waveform textures
  - streaming decode, so playback starts right away

## Get it running

The links below are **upstream** release builds of decks4all 1.420. They do
not contain this fork's changes. For the fork, build from source; for the
R36 Ultra, see [Installing on the R36 Ultra](#installing-on-the-r36-ultra).

| Platform               | Download                                                                                                                                                                                                           | How to start                                                              |
| ---------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------- |
| Handheld               | [PortMaster ZIP](https://github.com/kimschultzdev/decks4all/releases/download/1.420/decks4all-1.420-PortMaster.zip)                                                                                                | Extract into `roms/ports/`                                                |
| Mac with Apple Silicon | [Mac app ZIP](https://github.com/kimschultzdev/decks4all/releases/download/1.420/decks4all-1.420-macOS-arm64.zip)                                                                                                  | Extract and open decks4all.app. The app is ad hoc signed and unnotarized. |
| Windows x64            | [Windows ZIP](https://github.com/kimschultzdev/decks4all/releases/download/1.420/decks4all-1.420-Windows.zip)                                                                                                      | Extract and run decks4all.exe                                             |
| Linux x86_64           | [Linux archive](https://github.com/kimschultzdev/decks4all/releases/download/1.420/decks4all-1.420-Linux-x86_64.tar.gz)                                                                                            | See instructions for R36 ULTRA above                                      |
| Android                | [Debug APK](https://github.com/kimschultzdev/decks4all/releases/download/1.420/decks4all-1.420-Android-debug.apk)                                                                                                  | Test build for arm64-v8a and x86_64                                       |
| Mac build kit          | [Source and build script](https://github.com/kimschultzdev/decks4all/releases/download/1.420/decks4all-1.420-macOS.zip)                                                                                            | Extract and open Build on Mac.command                                     |
| Source                 | [ZIP](https://github.com/kimschultzdev/decks4all/releases/download/1.420/decks4all-1.420-source.zip) or [tar.gz](https://github.com/kimschultzdev/decks4all/releases/download/1.420/decks4all-1.420-source.tar.gz) | Build instructions are in docs/BUILDING.md                                |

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

## Licence

decks4all is free software: you can redistribute it and/or modify it under
the terms of the **GNU General Public License version 3** (or any later
version) as published by the Free Software Foundation. See [`LICENSE`](LICENSE).
It comes with no warranty.

Copyright (C) 2026 Kim Schultz · [@kimschultz.jpg](https://instagram.com/kimschultz.jpg) · [kimschultz.com.br](https://kimschultz.com.br)

The third-party parts keep their own licences (all compatible with the GPL);
they are listed in [`THIRD_PARTY.md`](THIRD_PARTY.md) and in the app under
Settings > Credits.
