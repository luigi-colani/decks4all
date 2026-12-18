# Bluetooth output and a wider master/headphone sync — design

Approved by the user on 2026-12-18.

## Intent

Bluetooth headphones (or a speaker) as the headphone/cue output, or as
master, in decks4all on the R36 Ultra, and a way to pair and pick Bluetooth
devices from the ArkOS front end. The user judges whether the Bluetooth
delay is acceptable; the app shows it and lets the sync setting cover it.

## Findings that shape it

- The R36 has bare ALSA (no PulseAudio/PipeWire). bluez-alsa 4.3.1 is now
  installed (`bluealsa` ALSA device, A2DP SBC). SDL 2.32.10 lists only the
  rk817 codec, never `bluealsa`, and refuses the name in
  `SDL_OpenAudioDevice`. With `AUDIODEV=bluealsa` and a NULL device name SDL
  reaches bluealsa (fails with "No such process" only because no headphones
  were connected).
- macOS, Windows and desktop Linux with PulseAudio/PipeWire already list
  paired Bluetooth devices as ordinary SDL outputs, and hotplug works.
- `hp_sync_ms` is clamped to ±150 in four places (settings load, row change,
  `engine_set_sync`). The master history (`MD_N` 32768 frames) and the cue
  ring (`CR_N` 32768 frames, 0.68 s at 48 kHz) both hold 400 ms at 48 kHz.
- EmulationStation's START menu is compiled in; ArkOS's own tools are
  scripts in `/opt/system` shown under **Options**, using `dialog` on tty1
  with `gptokeyb` for the gamepad (see `Controller Tester.sh`).

## Goals

1. Master / headphone sync range ±400 ms (2 ms steps) on every platform —
   the standard range, not tied to Bluetooth.
2. A **BLUETOOTH** entry in Settings > Audio routing device lists, on Linux
   only and only when bluealsa is installed (its ALSA config
   `/usr/share/alsa/alsa.conf.d/20-bluealsa.conf` or `/etc/alsa/conf.d/…`
   exists). Usable for master, headphone cue, and the per-deck outputs.
   Not shown on macOS/Windows/iOS/Android, where the OS lists Bluetooth
   devices itself.
3. Opening it: `AUDIODEV=bluealsa`, device name NULL, restore the variable
   afterwards (only this open sees it). The last connected headphones are
   used (bluealsa's default).
4. No headphones connected: playback continues on what is available; toast
   / routing line "Bluetooth: no device connected". A background check
   every 3 s (bluealsa's PCM list) reopens routing when a Bluetooth PCM
   appears or goes away while BLUETOOTH is chosen — SDL sends no hotplug
   event for it.
5. With BLUETOOTH in use the routing screen shows the delay bluealsa reports
   ("Bluetooth delay 210 ms").
6. Options > **Bluetooth** on ArkOS (`port/arkos/Bluetooth.sh`, installed to
   `/opt/system/Bluetooth.sh`): dialog menu driven by the gamepad —
   Bluetooth on/off (also at boot), search and pair (pair, trust, connect;
   no PIN), paired devices (connect, disconnect, forget), status.
7. README and CHANGELOG describe all of it.

## Non-goals

- No pairing UI inside decks4all.
- No codec choice (SBC only from the packaged bluez-alsa), no latency
  measurement beyond what bluealsa reports.
- No Bluetooth detection on macOS/Windows (names only; the ±400 ms range
  serves them).

## Approaches considered

- **AUDIODEV + SDL (chosen):** reuses the whole SDL output path (callbacks,
  cue ring, hotplug reopen). Cost: an environment variable set around one
  open call, and polling for connection changes.
- Own ALSA writer thread for bluealsa: more code, a second output path to
  keep in sync with the cue ring. Rejected.
- Make `bluealsa` the ALSA default device: would move the master and every
  other program to Bluetooth. Rejected.

## Left to the builder

- Where the poll runs (a small thread or the existing per-frame tick with a
  3 s timer and a non-blocking child), how the delay is read
  (`bluealsa-cli info <pcm>` "Delay" field), the exact label text.
- Tests: the sync clamps at ±400 on host; the device list with/without the
  bluealsa config (a test hook for its path); the open path with
  `AUDIODEV` restored. The real-headphone check is manual on the R36.
