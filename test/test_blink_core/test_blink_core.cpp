#include <string.h>

#include <unity.h>

#include "blink_core.h"

using blink::Controller;
using blink::Mode;

void setUp(void) {}
void tearDown(void) {}

void test_starts_in_blink_mode_with_led_off(void) {
    Controller controller;
    controller.begin(0U);

    TEST_ASSERT_EQUAL(static_cast<int>(Mode::Blink),
                      static_cast<int>(controller.mode()));
    TEST_ASSERT_FALSE(controller.ledOn());
}

void test_blink_toggles_every_period(void) {
    Controller controller;
    controller.begin(0U);

    controller.update(999U, false);
    TEST_ASSERT_FALSE(controller.ledOn());

    controller.update(1000U, false);
    TEST_ASSERT_TRUE(controller.ledOn());

    controller.update(1999U, false);
    TEST_ASSERT_TRUE(controller.ledOn());

    controller.update(2000U, false);
    TEST_ASSERT_FALSE(controller.ledOn());
}

void test_solid_and_off_modes_force_led_state(void) {
    Controller controller;
    controller.begin(0U);

    controller.setMode(Mode::Solid, 10U);
    controller.update(5000U, false);
    TEST_ASSERT_TRUE(controller.ledOn());

    controller.setMode(Mode::Off, 6000U);
    controller.update(7000U, false);
    TEST_ASSERT_FALSE(controller.ledOn());
}

void test_button_press_cycles_modes_once_after_debounce(void) {
    Controller controller;
    controller.begin(0U);

    controller.update(100U, true);
    TEST_ASSERT_EQUAL(static_cast<int>(Mode::Blink),
                      static_cast<int>(controller.mode()));

    /* Still bouncing: the press is not accepted yet. */
    controller.update(120U, false);
    controller.update(140U, true);
    TEST_ASSERT_EQUAL(static_cast<int>(Mode::Blink),
                      static_cast<int>(controller.mode()));

    /* Stable for 30 ms -> exactly one mode change. */
    controller.update(170U, true);
    TEST_ASSERT_EQUAL(static_cast<int>(Mode::Solid),
                      static_cast<int>(controller.mode()));
    controller.update(200U, true);
    TEST_ASSERT_EQUAL(static_cast<int>(Mode::Solid),
                      static_cast<int>(controller.mode()));
    controller.update(230U, true);
    TEST_ASSERT_EQUAL(static_cast<int>(Mode::Solid),
                      static_cast<int>(controller.mode()));
}

void test_mode_parser_rejects_unknown_text(void) {
    Mode mode = Mode::Blink;
    TEST_ASSERT_TRUE(Controller::parseMode("SOLID", &mode));
    TEST_ASSERT_EQUAL(static_cast<int>(Mode::Solid), static_cast<int>(mode));
    TEST_ASSERT_FALSE(Controller::parseMode("DISCO", &mode));
}

void test_status_line_is_machine_readable(void) {
    Controller controller;
    controller.begin(0U);
    controller.setMode(Mode::Solid, 0U);

    char status[96];
    const size_t length =
        controller.formatStatus(status, sizeof(status), 1234U, "v1.2.3");

    TEST_ASSERT_GREATER_THAN(0U, length);
    TEST_ASSERT_NOT_NULL(strstr(status, "STATUS mode=SOLID led=1"));
    TEST_ASSERT_NOT_NULL(strstr(status, "uptime_ms=1234"));
    TEST_ASSERT_NOT_NULL(strstr(status, "version=v1.2.3"));
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    UNITY_BEGIN();
    RUN_TEST(test_starts_in_blink_mode_with_led_off);
    RUN_TEST(test_blink_toggles_every_period);
    RUN_TEST(test_solid_and_off_modes_force_led_state);
    RUN_TEST(test_button_press_cycles_modes_once_after_debounce);
    RUN_TEST(test_mode_parser_rejects_unknown_text);
    RUN_TEST(test_status_line_is_machine_readable);
    return UNITY_END();
}
