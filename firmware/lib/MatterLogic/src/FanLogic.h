// FanLogic.h — hardware-independent rules for the smart fan.
//
// Pure C++17: no Arduino, ESP-IDF or Matter SDK includes, so it compiles on the
// host and is covered by the unit tests in test/ (pio test -e native).
//
// The fan is controlled through its own front panel:
//   - one SPEED button that cycles Off → Low → Medium → High → Off,
//   - one OSCILLATION button that toggles rocking,
//   - indicator LEDs for each speed and for oscillation, read back as inputs.
// The firmware "presses" the buttons with short GPIO pulses and reads the LEDs
// to learn the fan's real state.

#pragma once

#include <cstdint>

namespace matter_logic {

// Speed levels (FanControl SpeedSetting / SpeedCurrent).
enum FanSpeed : uint8_t {
    kFanSpeedOff    = 0,
    kFanSpeedLow    = 1,
    kFanSpeedMedium = 2,
    kFanSpeedHigh   = 3,
};

// Positions on the cyclic speed button: Off, Low, Medium, High.
constexpr uint8_t kSpeedButtonPositions = 4;

// Speed after one press of the cyclic speed button.
constexpr uint8_t nextSpeedOnPress(uint8_t speed,
                                   uint8_t positions = kSpeedButtonPositions) {
    return static_cast<uint8_t>((speed + 1) % positions);
}

// How many presses of the cyclic speed button take the fan from `current` to
// `target` (0 if already there). E.g. High → Low is 2 presses (High → Off → Low).
constexpr uint8_t speedButtonPresses(uint8_t current, uint8_t target,
                                     uint8_t positions = kSpeedButtonPositions) {
    return static_cast<uint8_t>((target % positions + positions - current % positions) % positions);
}

// Speed shown by the panel LEDs. The highest lit LED wins; none lit means off.
constexpr uint8_t speedFromIndicators(bool lowLit, bool mediumLit, bool highLit) {
    return highLit ? kFanSpeedHigh : mediumLit ? kFanSpeedMedium : lowLit ? kFanSpeedLow : kFanSpeedOff;
}

// Clamp a requested speed to the fan's maximum.
constexpr uint8_t clampSpeed(uint8_t speed, uint8_t speedMax) {
    return speed > speedMax ? speedMax : speed;
}

// FanControl PercentSetting for a speed level: 0 for off, 100 for max, evenly
// spaced in between (0 / 33 / 66 / 100 with three speeds).
constexpr uint8_t speedToPercent(uint8_t speed, uint8_t speedMax) {
    return speedMax == 0 || speed == 0 ? 0
         : speed >= speedMax           ? 100
         : static_cast<uint8_t>(speed * 100u / speedMax);
}

// Keep only the rock (oscillation) directions the fan supports.
constexpr uint8_t maskRockSetting(uint8_t rockSetting, uint8_t rockSupport) {
    return static_cast<uint8_t>(rockSetting & rockSupport);
}

constexpr bool rockSettingIsSupported(uint8_t rockSetting, uint8_t rockSupport) {
    return (rockSetting & static_cast<uint8_t>(~rockSupport)) == 0;
}

}  // namespace matter_logic
