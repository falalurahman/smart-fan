# AGENTS.md — working on the smart fan

Guide for people and coding agents (Claude Code, Codex, Cursor...). The smart
fan is an ordinary pedestal fan made Matter-controllable. An ESP32 "presses"
the fan's front-panel buttons and reads its indicator LEDs, and the fan shows
up in Apple Home / Google Home as a three-speed fan with oscillation.

This repo follows the
[matter-template](https://github.com/falalurahman/matter-template) structure;
see that repo's AGENTS.md for background on the shared parts.

**Contents:** [Layout](#repository-layout) · [Prerequisites](#prerequisites) ·
[Build](#build) · [Test](#unit-tests) · [Flash and monitor](#flash-and-monitor) ·
[Commission](#commission-pair-the-fan) · [Firmware architecture](#firmware-architecture) ·
[Pins](#pins) · [Configuration rules](#configuration-rules) ·
[Troubleshooting](#troubleshooting) · [Rules for agents](#rules-for-agents)

---

## Repository layout

```
.
├── firmware/                    PlatformIO project (ESP-IDF + Arduino as a component)
│   ├── platformio.ini           targets: esp32-c6-devkitc-1 (WiFi), esp32-h2-devkitm-1 (Thread), native (tests)
│   ├── CMakeLists.txt           ESP-IDF project file (CHIP_HAVE_CONFIG_H, per-target lockfiles)
│   ├── sdkconfig.defaults*      ESP-IDF settings: shared + per chip
│   ├── dependencies.lock.*      pinned ESP-IDF component versions, one file per chip
│   ├── partitions.csv           4 MB flash layout (3 MB app, coredump partition)
│   ├── main/main.cpp            application: pulse state machine, LED inputs, commissioning flow
│   ├── lib/MatterEndpoints/     MatterInit (node lifecycle), MatterMultiSpeedFan (fan endpoint)
│   ├── lib/MatterLogic/         FanLogic.h: hardware-independent rules (host-tested)
│   ├── scripts/                 PlatformIO build hooks
│   ├── test/                    Unity unit tests, run on the host
│   └── docs/                    design notes, fan endpoint guide, network notes
├── hardware/kicad/              PCB (KiCad project)
├── hardware/fab/gerbers/        fabrication files for the boards ordered so far
├── cad/                         enclosure / mechanical parts
├── AGENTS.md                    this file
└── CLAUDE.md                    pointer to this file for Claude Code
```

---

## Prerequisites

- [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html)
  (`pio`), or VS Code with the PlatformIO IDE extension. If `pio` isn't on your
  `PATH`, use `~/.platformio/penv/bin/pio`.
- A host C++ compiler for the unit tests (`xcode-select --install` on macOS).
- Network access for the first build: toolchains, esp_matter, and the
  MatterDeviceProvider and Adafruit NeoPixel libraries are downloaded.
- For the ESP32-H2 build: a Thread Border Router (HomePod mini, Apple TV 4K,
  Nest Hub 2nd gen...).

All commands below run from `firmware/`.

---

## Build

```bash
pio run                           # both targets, one after another
pio run -e esp32-c6-devkitc-1     # WiFi build
pio run -e esp32-h2-devkitm-1     # Thread build
```

A Matter build uses most of the machine's CPU and RAM. Build one target at a
time and never start builds in parallel; prefix with `nice -n 15` to keep the
machine responsive. The first build of each target takes several minutes.

After changing `sdkconfig.defaults*`, `CMakeLists.txt` or the platform version,
delete that target's generated config and build folder:

```bash
rm -rf .pio/build/esp32-h2-devkitm-1 sdkconfig.esp32-h2-devkitm-1
```

---

## Unit tests

```bash
pio test -e native
```

Always pass `-e native`; a plain `pio test` runs nothing. The tests cover
`lib/MatterLogic/src/FanLogic.h`: speed-button pulse counting, reading the
speed from the indicator LEDs, speed-to-percent mapping, and rock masking.
Keep new hardware-independent rules there, with tests in `test/`.

---

## Flash and monitor

```bash
pio run -e esp32-c6-devkitc-1 -t upload -t monitor
pio device monitor -e esp32-h2-devkitm-1
pio run -e esp32-h2-devkitm-1 -t erase       # wipe pairing data and network credentials
```

The firmware waits up to 10 s for the serial monitor to connect (USB CDC), so
early output isn't lost. Coredumps are saved to flash; decode them with
`pio run -e <env> -t coredump-info` if the board crashes.

---

## Commission (pair) the fan

1. Flash and open the monitor. While unpaired, the firmware prints:

   ```
   ──────── Matter pairing ────────
   Vendor              : DIY Matter (0xFFF1)
   Product             : Matter Smart Fan (0x8000)
   Serial number       : SF-2625-002
   Setup passcode      : 26250003
   Discriminator       : 1002
   Manual pairing code : 05198716022
   QR code payload     : MT:...
   QR code (open URL)  : https://project-chip.github.io/connectedhomeip/qrcode.html?data=MT%3A...
   ```

   A `WARNING: the stack is not using the build-flag setup codes` line means the
   custom providers aren't active (see [Troubleshooting](#troubleshooting)).
2. Add the accessory in your Matter app with the QR code or the manual code. The
   phone hands over WiFi (C6) or Thread (H2) credentials over BLE.
3. On the H2 board, the status LED shows the state: red = not commissioned,
   yellow = waiting for pairing, blinking blue = reconnecting, green = ready.
4. To reset: hold the decommission button for 5 s, or erase the flash.

The setup codes and product name are the `MATTER_DEVICE_*` flags in
`[esp32_common]` in `platformio.ini`, applied by the
[MatterDeviceProvider](https://github.com/falalurahman/matter-device-provider)
library. **Discriminator `1002` is also used by the plant sensor.** Give each
device on your network its own discriminator.

---

## Firmware architecture

```
main.cpp ──► MatterInit             (node lifecycle; installs MatterDeviceProvider before esp_matter::start())
         ├─► MatterMultiSpeedFan    (FanControl endpoint: SpeedSetting/SpeedCurrent, RockSetting, FanMode, Percent*)
         │      └─► FanLogic.h      (clamping, masking, percent mapping)
         └─► FanLogic.h             (button-press counting, LED → speed)
```

- **No `Matter.h`.** Nothing depends on Arduino's `ArduinoMatter` class, so the
  framework package never needs patching. See
  [firmware/docs/IMPLEMENTATION_NOTES.md](firmware/docs/IMPLEMENTATION_NOTES.md).
- **Startup order:** `MatterInit::init()` → `SmartFan.begin()` + callbacks →
  `MatterInit::start()`.
- **Matter callbacks run on the CHIP task.** `onSpeedChange` / `onRockChange`
  only store the target under a mutex. The pulse state machine in `loop()`
  presses the buttons.
- **Physical changes flow back to Matter.** When someone uses the fan's own
  buttons, `loop()` reads the indicator LEDs and updates the Matter attributes
  without pulsing (`setSpeed(speed, false)`, `setRockSetting(bits, false)`).

The endpoint's attribute behaviour is documented in
[firmware/docs/MatterMultiSpeedFan_Guide.md](firmware/docs/MatterMultiSpeedFan_Guide.md).

---

## Pins

Set per board as `-D` flags in `platformio.ini`:

| Function | ESP32-C6 | ESP32-H2 |
|---|---|---|
| Speed button (output pulse) | 4 | 11 |
| Speed LED Low / Medium / High (input, active low) | 5 / 6 / 7 | 1 / 2 / 3 |
| Oscillation button (output pulse) | 18 | 10 |
| Oscillation LED (input, active low) | 19 | 4 |
| Decommission button (input, active low) | 22 | 5 |
| Status LED (WS2812) | — | 8 |

---

## Configuration rules

- **ESP-IDF settings go in `sdkconfig.defaults` or `sdkconfig.defaults.<chip>`.**
  The generated `sdkconfig.<env>` files are gitignored.
- **Commit `dependencies.lock.<chip>`** (pinned component versions, one per chip).
- **Pinned versions:** the pioarduino platform (in `[esp32_common]`), esp_matter
  (`~1.4.0` in `main/idf_component.yml`) and MatterDeviceProvider (`#v1.0.0` in
  `lib_deps`). Upgrade one at a time, rebuild both targets and retest pairing.
- To work on MatterDeviceProvider alongside this project, temporarily use
  `symlink://../../matter-device-provider` in `lib_deps`, and never commit it.

---

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `'_init' is a protected member of 'ArduinoMatter'` or other `Matter.h` errors | Something is including `Matter.h` again. Use `MatterInit` instead. |
| `WARNING: the stack is not using the build-flag setup codes` | `CONFIG_CUSTOM_*_PROVIDER` missing, or a stale `sdkconfig.<env>`: delete it and rebuild. |
| `Source 'managed_components/...' not found` | Building the other chip removed or swapped the version of a shared component (the C6 and H2 lockfiles pin different esp-dsp versions). `scripts/ensure_managed_components.py` normally detects it and reconfigures; otherwise delete `.pio/build/<env>/CMakeCache.txt`. |
| `git-data/head-ref ... No such file or directory` | Repository has no commits (fresh `git init`): commit once, then build. |
| Fan speed drifts out of sync | The pulse timing (400 ms / 200 ms) is too short for the fan's button. Adjust it in `pulseFanSpeedControl()`. |
| H2 commissions but never comes online | No Thread Border Router on the phone's network. |

---

## Rules for agents

- Run `pio test -e native` and both firmware builds (**one at a time**) before
  committing firmware changes, and report the results.
- Never include `Matter.h` or patch files under `~/.platformio/packages` or the
  PlatformIO packages folder. Use `MatterInit` and esp_matter directly.
- Never commit generated or local files: `sdkconfig.<env>`, `.pio/`,
  `managed_components/`, KiCad backups and caches.
- Keep hardware-independent logic in `lib/MatterLogic` with tests.
- Don't change pins, pulse timing, setup codes or pinned versions unless asked.
