# Matter Smart Fan

Makes an ordinary pedestal fan controllable from Apple Home, Google Home or any
Matter controller. An ESP32 board presses the fan's own speed and oscillation
buttons and reads its indicator LEDs, so the fan appears as a three-speed fan
with oscillation, and manual button presses stay in sync.

- **`firmware/`**: PlatformIO + ESP-IDF + Arduino firmware. ESP32-C6 (Matter over
  WiFi) or ESP32-H2 (Matter over Thread), BLE commissioning, host unit tests.
- **`hardware/`**: PCB (KiCad) and fabrication files.
- **`cad/`**: enclosure and mechanical parts.

```bash
cd firmware
pio test -e native                                   # unit tests on your computer
pio run -e esp32-c6-devkitc-1 -t upload -t monitor   # build, flash, watch the log
```

See [AGENTS.md](AGENTS.md) for building, flashing, pairing and the firmware design.
