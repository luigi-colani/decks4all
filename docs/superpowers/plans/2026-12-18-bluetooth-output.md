# Bluetooth output and ±400 ms sync Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Bluetooth (bluealsa) as an output choice in decks4all on Linux, a ±400 ms master/headphone sync on every platform, and an ArkOS Options > Bluetooth menu for pairing.

**Architecture:** A small module `src/btout.c` knows whether bluealsa is installed, opens it through SDL with `AUDIODEV=bluealsa`, and polls `bluealsa-cli` in a thread for connection and delay. `open_out` and `cycle_device` route the sentinel device name `BLUETOOTH` to it; the main loop reapplies routing when the poll sees a change. The ArkOS menu is a standalone dialog script.

**Tech Stack:** C (gnu11), SDL 2, bluez-alsa 4.3.1 (`bluealsa-cli`), bash + dialog + gptokeyb.

**Spec:** `docs/superpowers/specs/2026-12-18-bluetooth-output-design.md`

## Global Constraints

- Sync range ±400 ms, 2 ms steps, on every platform (`HP_SYNC_MAX_MS 400`).
- BLUETOOTH entry only on Linux (`__linux__ && !__ANDROID__`) and only when a bluealsa ALSA config exists: `/usr/share/alsa/alsa.conf.d/20-bluealsa.conf` or `/etc/alsa/conf.d/20-bluealsa.conf`.
- The device name stored in settings is the literal `BLUETOOTH`.
- `AUDIODEV` is set only around the one open call and restored (or unset) afterwards.
- Poll interval 3 s; never block the audio or UI thread on `bluealsa-cli`.
- Commits: only when the user asks; no Claude attribution lines.
- README fork section and docs/CHANGELOG.md "Unreleased (fork)" describe every change.

## Review Focus

- A settings.conf from another machine says `out_dev = BLUETOOTH` but bluealsa is missing: the app must fall back to the system default with a toast, not end silent.
- Headphones disconnect mid-set while BLUETOOTH is the cue output: the master keeps playing; the cue reopens on reconnect.
- `bluealsa-cli` missing or hanging: the poll thread must time out/skip, not stall shutdown.
- Old settings with `hp_sync_ms = 150` keep working; `500` loads as 400.
- macOS/Windows builds compile `btout.c` to stubs and never list BLUETOOTH.

---

### Task 1: ±400 ms sync range

**Files:**
- Modify: `src/od2.h` (add `#define HP_SYNC_MAX_MS 400`), `src/settings.c` (load clamp, row change clamp), `src/engine.c` (`engine_set_sync` clamp)
- Test: `test/bt_output.sh` (new; sync part)

**Interfaces:**
- Produces: `HP_SYNC_MAX_MS` (int ms).

- [ ] **Step 1: Write the failing test** `test/bt_output.sh`, sync part: settings.conf with `out_mode = 3` (TWO DEVICES) and `hp_sync_ms = 390`; script `0:settings=1,0:sub=2,0:subsel=9,1:press=RIGHT,1:release=RIGHT,1.2:press=RIGHT,1.2:release=RIGHT,1.4:press=RIGHT,1.4:release=RIGHT` ... (six RIGHTs). Assert `hp_sync_ms = 400` saved. Second run with `hp_sync_ms = 500` in the file and no presses: assert saved `400`. Third with `-500`: `-400`. Check the out_mode number against `OUT_MODE_NAMES` first.
- [ ] **Step 2: Run** `sh test/bt_output.sh` — Expected: FAIL, saved 150.
- [ ] **Step 3: Implement** the three clamps with `HP_SYNC_MAX_MS`; update the settings.conf comment line if it names 150.
- [ ] **Step 4: Run** `sh test/bt_output.sh` — Expected: `bt_output: sync ok`. Then `MAKE checks` subset: `sh test/mixer_mode.sh` and `sh test/player_test.sh` still pass.
- [ ] **Step 5:** README "Headphone/master cue sync" (+/- 150 → +/- 400), CHANGELOG line.

### Task 2: btout module and the BLUETOOTH device entry

**Files:**
- Create: `src/btout.c`, `src/btout.h`
- Modify: `Makefile` (SRC, HDR, checks), `src/engine.c` (`open_out`), `src/settings.c` (`cycle_device`, `dev_label`)
- Test: `test/bt_output.sh` (device part)

**Interfaces:**
- Produces (btout.h):
  - `#define BT_DEV_NAME "BLUETOOTH"`
  - `int bt_available(void);` — 1 on Linux when a bluealsa config exists. Test hook: env `OD2_BT_CONF` replaces the path list with one path.
  - `int bt_is(const char *name);` — `name && !strcmp(name, BT_DEV_NAME)`.
  - `SDL_AudioDeviceID bt_open(const SDL_AudioSpec *want, SDL_AudioSpec *have, int flags);` — saves `AUDIODEV`, sets `bluealsa`, `SDL_OpenAudioDevice(NULL, 0, …)`, restores.
- Consumes: nothing from Task 1.

- [ ] **Step 1: Write the failing test** (device part of `test/bt_output.sh`):
  - with `OD2_BT_CONF=$base/bt.conf` (file exists): script cycles row 1 (Master output) LEFT once from SYSTEM DEFAULT (wraps to the last entry); assert `out_dev = BLUETOOTH` saved and the log has `audio: master on BLUETOOTH`.
  - with `OD2_BT_CONF=$base/missing.conf`: same presses; assert `out_dev` is not `BLUETOOTH`.
  - with `out_dev = BLUETOOTH` in settings.conf and the conf missing: the app starts, log has `master on system default` (fallback in `engine_routing_apply` already exists — verify).
  - `AUDIODEV` restore: a C check in `test/bt_test.c` built like `test/lowres_test.c`: `setenv("AUDIODEV","hw:9",1); bt_open(...)` with `SDL_AUDIODRIVER=dummy`; assert `getenv("AUDIODEV")` is `"hw:9"`; again with it unset → still unset afterwards.
- [ ] **Step 2: Run** — Expected: FAIL (no BLUETOOTH, btout.h missing).
- [ ] **Step 3: Implement** `btout.c` (non-Linux: `bt_available` returns 0, `bt_open` returns 0); `open_out`: `bt_is(name) ? bt_open(&want, have, fl) : SDL_OpenAudioDevice(...)` for both opens; `cycle_device`: one extra slot after the SDL devices when `bt_available()`; `dev_label` prints `BLUETOOTH`.
- [ ] **Step 4: Run** `sh test/bt_output.sh` and the bt_test check — Expected: `bt_output: device ok`, `bt_test: ok`.
- [ ] **Step 5:** Cross-build `make build/decks4all.aarch64` — Expected: rc 0. Windows/macOS: compile check of `btout.c` with `-U__linux__` is enough (`cc -c -U__linux__ src/btout.c`).

### Task 3: Connection and delay poll, reopen, status line

**Files:**
- Modify: `src/btout.c/.h`, `src/main.c` (main loop: reapply on change), `src/ui.c` (routing page device line)
- Test: `test/bt_output.sh` (poll part), fake CLI `test/fake-bluealsa-cli.sh`

**Interfaces:**
- Produces:
  - `void bt_poll_start(void); void bt_poll_stop(void);` — thread, only while `bt_available()`; runs `$OD2_BT_CLI` (default `bluealsa-cli`) `list-pcms` every 3 s, picks the first path containing `/a2dpsrc/sink`, then `info <path>` and parses the `Delay:` line (number + unit; ms if unit `ms`, else value/10 ms — check real output on the device and fix the parser to it).
  - `int bt_connected(void);` `int bt_delay_ms(void);` (−1 unknown)
  - `int bt_take_change(void);` — 1 once after the connected state flipped.
- Consumes: `bt_is`, `BT_DEV_NAME` (Task 2).

- [ ] **Step 1: Write the failing test:** fake CLI script that prints a sink path for `list-pcms` when `$base/connected` exists, and `Delay: 210.0 ms` for `info`. Run with `out_dev`= system default, `cue_dev = BLUETOOTH`, TWO DEVICES, script creates nothing; at 2 s the shell touches `connected` (background `sleep 2; touch`); assert the log has `bluetooth: connected, delay 210 ms` and a second `audio: cue on BLUETOOTH` after it, and the routing page screenshot line contains no crash. Then remove `connected`: log `bluetooth: disconnected`.
- [ ] **Step 2: Run** — Expected: FAIL (no bluetooth log lines).
- [ ] **Step 3: Implement** the thread (`popen`, read with a 2 s budget; skip the round when the command is missing), log lines `bluetooth: connected, delay %d ms` / `bluetooth: disconnected`, main loop: `if (bt_take_change() && (bt_is(g_set.out_dev)||bt_is(g_set.cue_dev)||bt_is(g_set.deck_dev[0])||bt_is(g_set.deck_dev[1]))) { audio_apply_routing(); ui_toast(...); }`. Routing page bottom line: when any routing device is BLUETOOTH, `Bluetooth: connected · delay 210 ms` or `Bluetooth: no device connected` (LOOPC colour) instead of the device list. Start/stop the thread in main start/shutdown.
- [ ] **Step 4: Run** `sh test/bt_output.sh` — Expected: `bt_output: ok`; `make checks` passes except the known `features`.
- [ ] **Step 5:** README: Bluetooth output section (Linux only, bluealsa, how to choose, delay line, sync ±400), CHANGELOG.

### Task 4: ArkOS Options > Bluetooth

**Files:**
- Create: `port/arkos/Bluetooth.sh`
- Modify: README (install + use), CHANGELOG
- Test: `bash -n port/arkos/Bluetooth.sh`, `shellcheck` if installed; manual run on the R36.

**Interfaces:** none with the C code.

- [ ] **Step 1:** Script modelled on `/opt/system/Advanced/Controller Tester.sh` for fonts, `DIALOGRC=/opt/inttools/noshadows.dialogrc`, `gptokeyb -1 Bluetooth.sh -c /opt/inttools/keys.gptk`, output to `/dev/tty1`, gptokeyb killed on exit. Main menu (dialog `--menu`): `Bluetooth: ON/OFF` (toggle with `systemctl enable/disable --now bluetooth`), `Search and pair` (`bluetoothctl --timeout 15 scan on`, list `bluetoothctl devices` by name, chosen → `pair`, `trust`, `connect`, result shown), `Paired devices` (submenu per device: Connect / Disconnect / Forget = `remove`), `Status` (controller, connected devices, bluealsa PCMs), `Exit`. Pairing needs no PIN: run `bluetoothctl` with `agent NoInputNoOutput` + `default-agent` in the same session.
- [ ] **Step 2:** `bash -n` — Expected: no output.
- [ ] **Step 3:** Install on the R36 to `/opt/system/Bluetooth.sh` (chmod 755); open Options in EmulationStation (user restarts ES or it rescans); with headphones in pairing mode: search, pair, connect; then in decks4all pick BLUETOOTH as headphone output; note the delay shown. This step needs the user's headphones — ask them to put them in pairing mode.
- [ ] **Step 4:** README: Options > Bluetooth, install line, measured delay.

### Final

- [ ] `make checks` (expected: all pass except the known upstream `features`), cross-build, install on the R36 (backup the previous binary), README/CHANGELOG reviewed.
