# Implementation Notes

How the smart-fan firmware is put together, and why it no longer uses Arduino's
`Matter.h`.

## Why not `Matter.h` / `ArduinoMatter`

The first version of `MatterMultiSpeedFan` called `ArduinoMatter::_init()` to
create the Matter node. `_init()` is protected, so it only compiled after
`friend class MatterMultiSpeedFan;` was added to `Matter.h` **inside the
downloaded pioarduino framework package**. Every time PlatformIO re-downloaded
the framework (a platform update, a cache clear, a new machine), that line
disappeared and the build failed.

The firmware now follows the
[matter-template](https://github.com/falalurahman/matter-template) structure:
it uses the esp_matter SDK directly and reuses only Arduino's `MatterEndPoint`
base class. Nothing in the framework package needs to be patched.

If your local framework copy still contains the patched line
(`framework-arduinoespressif32/libraries/Matter/src/Matter.h`), it's now unused
and harmless. It disappears the next time the package is re-downloaded.

## Layout

```
firmware/
├── main/main.cpp                        application: pins, pulse state machine, LED, commissioning flow
├── lib/MatterEndpoints/src/
│   ├── MatterInit.{h,cpp}               node lifecycle (init, start, status, decommission)
│   └── MatterMultiSpeedFan.{h,cpp}      FanControl endpoint: MultiSpeed + Rocking
├── lib/MatterLogic/src/FanLogic.h       pure C++ fan rules, unit-tested on the host
└── test/test_fan_logic/                 Unity tests (pio test -e native)
```

Device identity and setup codes come from the
[MatterDeviceProvider](https://github.com/falalurahman/matter-device-provider)
library, pinned to a tag in `platformio.ini`.

## Start-up order

```cpp
MatterInit::init();                  // 1. node (endpoint 0) + attribute/identify callbacks
SmartFan.begin(3, ROCK_LEFT_RIGHT);  // 2. fan endpoint (endpoint 1)
SmartFan.onChangeSpeed(...);
SmartFan.onChangeRock(...);
MatterInit::start();                 // 3. install MatterDeviceProvider, then esp_matter::start()
```

`MatterInit::start()` matches what `Matter.begin()` did: it sets the OpenThread
platform config on Thread builds, starts esp_matter with an event handler, and
reopens the commissioning window when the last fabric is removed.

| Old (`Matter.h`) | New |
|---|---|
| `ArduinoMatter::_init()` inside `SmartFan.begin()` | `MatterInit::init()` before `SmartFan.begin()` |
| `Matter.begin()` | `MatterInit::start()` |
| `initMatterDeviceProviders()` after `Matter.begin()` | `MatterDeviceProvider::install()` inside `MatterInit::start()`, **before** `esp_matter::start()` |
| `Matter.isDeviceCommissioned()` | `MatterInit::isCommissioned()` |
| `Matter.decommission()` | `MatterInit::decommission()` |
| `WiFi.status()` / `ThreadStackMgr().IsThreadAttached()` | `MatterInit::isConnected()` |
| `getMatterManualPairingCode()` / `getMatterQRCodeUrl()` | `MatterDeviceProvider::getManualPairingCode()` / `printPairingInfo()` |

Installing the providers after `Matter.begin()` (the old code) was too late:
by then the commissioning window was already open with the SDK test codes
(passcode `20202021`, discriminator `3840`), not the configured
`26250003` / `1002`.

## Attribute flow

`MatterInit::init()` registers one attribute callback for the whole node. Each
endpoint passes `this` as `priv_data` when it is created, so the callback
dispatches `PRE_UPDATE` writes to `MatterMultiSpeedFan::attributeChangeCB()`.
That method validates the value (clamping speed, masking rock bits via
`FanLogic.h`), calls the application callbacks (`onSpeedChange`,
`onRockChange` in `main.cpp`), and keeps `FanMode`, `SpeedCurrent` and
`PercentCurrent` consistent for HomeKit.

Callbacks run on the Matter (CHIP) task, not in `loop()`, so `main.cpp` only
records the target state there (under a mutex) and the pulse state machine in
`loop()` presses the fan's buttons.

## Physical control

The fan is driven through its own front panel:

- **Speed:** one button cycles Off → Low → Medium → High → Off. To reach a
  target speed the firmware sends `speedButtonPresses(current, target)` pulses
  (400 ms high, 200 ms low).
- **Oscillation:** one button toggles rocking (one 200 ms pulse).
- **Indicator LEDs** are read back on input pins (active low).
  `speedFromIndicators()` turns them into a speed. The highest lit LED wins.

All of these rules are in `lib/MatterLogic/src/FanLogic.h` and covered by
`test/test_fan_logic`.
