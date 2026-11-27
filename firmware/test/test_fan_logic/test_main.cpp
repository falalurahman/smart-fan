// Host unit tests for matter_logic fan rules — pio test -e native
//
// These cover the decisions main.cpp and MatterMultiSpeedFan make: how many
// presses of the fan's cyclic speed button reach a target speed, how the
// panel LEDs map to a speed, and how speeds and rock settings are validated.

#include <unity.h>

#include "FanLogic.h"

using namespace matter_logic;

void setUp() {}
void tearDown() {}

// ── Cyclic speed button ─────────────────────────────────────────────────────
static void test_next_speed_cycles_off_low_medium_high() {
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedLow, nextSpeedOnPress(kFanSpeedOff));
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedMedium, nextSpeedOnPress(kFanSpeedLow));
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedHigh, nextSpeedOnPress(kFanSpeedMedium));
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedOff, nextSpeedOnPress(kFanSpeedHigh));
}

static void test_no_presses_when_already_at_target() {
    for (uint8_t s = 0; s < kSpeedButtonPositions; s++) {
        TEST_ASSERT_EQUAL_UINT8(0, speedButtonPresses(s, s));
    }
}

static void test_presses_going_up() {
    TEST_ASSERT_EQUAL_UINT8(1, speedButtonPresses(kFanSpeedOff, kFanSpeedLow));
    TEST_ASSERT_EQUAL_UINT8(3, speedButtonPresses(kFanSpeedOff, kFanSpeedHigh));
    TEST_ASSERT_EQUAL_UINT8(1, speedButtonPresses(kFanSpeedMedium, kFanSpeedHigh));
}

static void test_presses_wrap_around_through_off() {
    // High -> Off -> Low
    TEST_ASSERT_EQUAL_UINT8(2, speedButtonPresses(kFanSpeedHigh, kFanSpeedLow));
    // Medium -> High -> Off
    TEST_ASSERT_EQUAL_UINT8(2, speedButtonPresses(kFanSpeedMedium, kFanSpeedOff));
    // Low -> Medium -> High -> Off
    TEST_ASSERT_EQUAL_UINT8(3, speedButtonPresses(kFanSpeedLow, kFanSpeedOff));
}

static void test_pressing_n_times_reaches_target() {
    // Simulate the pulse state machine for every start/target pair.
    for (uint8_t from = 0; from < kSpeedButtonPositions; from++) {
        for (uint8_t to = 0; to < kSpeedButtonPositions; to++) {
            uint8_t speed = from;
            const uint8_t presses = speedButtonPresses(from, to);
            for (uint8_t i = 0; i < presses; i++) speed = nextSpeedOnPress(speed);
            TEST_ASSERT_EQUAL_UINT8(to, speed);
            TEST_ASSERT_TRUE(presses < kSpeedButtonPositions);
        }
    }
}

static void test_presses_match_original_formula() {
    // main.cpp used (expected - current + 4) % 4 before the refactor.
    for (int from = 0; from < 4; from++) {
        for (int to = 0; to < 4; to++) {
            TEST_ASSERT_EQUAL_UINT8((to - from + 4) % 4, speedButtonPresses(from, to));
        }
    }
}

// ── Indicator LEDs ──────────────────────────────────────────────────────────
static void test_no_led_lit_means_off() {
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedOff, speedFromIndicators(false, false, false));
}

static void test_single_led_lit() {
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedLow, speedFromIndicators(true, false, false));
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedMedium, speedFromIndicators(false, true, false));
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedHigh, speedFromIndicators(false, false, true));
}

static void test_highest_lit_led_wins() {
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedHigh, speedFromIndicators(true, true, true));
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedMedium, speedFromIndicators(true, true, false));
    TEST_ASSERT_EQUAL_UINT8(kFanSpeedHigh, speedFromIndicators(true, false, true));
}

// ── Speed validation and percent mapping ────────────────────────────────────
static void test_clamp_speed() {
    TEST_ASSERT_EQUAL_UINT8(2, clampSpeed(2, 3));
    TEST_ASSERT_EQUAL_UINT8(3, clampSpeed(3, 3));
    TEST_ASSERT_EQUAL_UINT8(3, clampSpeed(7, 3));
}

static void test_speed_to_percent_three_speeds() {
    // Same values main.cpp hard-coded before: 0 / 33 / 66 / 100.
    TEST_ASSERT_EQUAL_UINT8(0, speedToPercent(0, 3));
    TEST_ASSERT_EQUAL_UINT8(33, speedToPercent(1, 3));
    TEST_ASSERT_EQUAL_UINT8(66, speedToPercent(2, 3));
    TEST_ASSERT_EQUAL_UINT8(100, speedToPercent(3, 3));
}

static void test_speed_to_percent_edge_cases() {
    TEST_ASSERT_EQUAL_UINT8(100, speedToPercent(5, 3));   // above max
    TEST_ASSERT_EQUAL_UINT8(0, speedToPercent(1, 0));     // no speeds
    TEST_ASSERT_EQUAL_UINT8(50, speedToPercent(1, 2));
}

// ── Rock (oscillation) settings ─────────────────────────────────────────────
static void test_rock_setting_masked_to_support() {
    const uint8_t leftRight = 0x01, upDown = 0x02, round = 0x04;
    TEST_ASSERT_EQUAL_HEX8(leftRight, maskRockSetting(leftRight | upDown, leftRight));
    TEST_ASSERT_EQUAL_HEX8(0, maskRockSetting(round, leftRight));
    TEST_ASSERT_EQUAL_HEX8(leftRight | round, maskRockSetting(0x07, leftRight | round));
}

static void test_rock_setting_supported_check() {
    TEST_ASSERT_TRUE(rockSettingIsSupported(0x00, 0x01));
    TEST_ASSERT_TRUE(rockSettingIsSupported(0x01, 0x01));
    TEST_ASSERT_FALSE(rockSettingIsSupported(0x02, 0x01));
    TEST_ASSERT_FALSE(rockSettingIsSupported(0x03, 0x01));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_next_speed_cycles_off_low_medium_high);
    RUN_TEST(test_no_presses_when_already_at_target);
    RUN_TEST(test_presses_going_up);
    RUN_TEST(test_presses_wrap_around_through_off);
    RUN_TEST(test_pressing_n_times_reaches_target);
    RUN_TEST(test_presses_match_original_formula);
    RUN_TEST(test_no_led_lit_means_off);
    RUN_TEST(test_single_led_lit);
    RUN_TEST(test_highest_lit_led_wins);
    RUN_TEST(test_clamp_speed);
    RUN_TEST(test_speed_to_percent_three_speeds);
    RUN_TEST(test_speed_to_percent_edge_cases);
    RUN_TEST(test_rock_setting_masked_to_support);
    RUN_TEST(test_rock_setting_supported_check);
    return UNITY_END();
}
