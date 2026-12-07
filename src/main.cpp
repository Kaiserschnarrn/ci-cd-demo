/******************************************************************************
 * BlinkOps -- firmware entry point.
 *
 * Hardware:
 *   D13 : built-in LED (active high)
 *   D2  : push button to GND, internal pull-up (active low)
 *
 * Serial protocol (115200 8N1):
 *   PING                 -> PONG
 *   STATUS?              -> STATUS mode=... led=... uptime_ms=... version=...
 *   MODE BLINK|SOLID|OFF -> OK mode=...
 *   VERSION?             -> VERSION <version>
 *   HELP                 -> command list
 ******************************************************************************/

#include <Arduino.h>

#include "blink_core.h"
#include "fw_version.h"

namespace {

const uint8_t kLedPin = LED_BUILTIN;
const uint8_t kButtonPin = 2U;
const uint32_t kStatusPeriodMs = 1000U;
const size_t kLineCapacity = 64U;

blink::Controller g_controller;
char g_line[kLineCapacity];
size_t g_line_length = 0U;
uint32_t g_last_status_ms = 0U;

void printStatus(uint32_t now_ms) {
    char status[96];
    g_controller.formatStatus(status, sizeof(status), now_ms, FW_VERSION);
    Serial.println(status);
}

void handleCommand(char *line, uint32_t now_ms) {
    if (line[0] == '\0') {
        return;
    }

    if (strcmp(line, "PING") == 0) {
        Serial.println(F("PONG"));
        return;
    }

    if (strcmp(line, "STATUS?") == 0) {
        printStatus(now_ms);
        return;
    }

    if (strcmp(line, "VERSION?") == 0) {
        Serial.print(F("VERSION "));
        Serial.println(F(FW_VERSION));
        return;
    }

    if (strncmp(line, "MODE ", 5U) == 0) {
        blink::Mode mode;
        if (blink::Controller::parseMode(line + 5, &mode)) {
            g_controller.setMode(mode, now_ms);
            Serial.print(F("OK mode="));
            Serial.println(blink::Controller::modeName(mode));
        } else {
            Serial.println(F("ERR invalid mode"));
        }
        return;
    }

    if (strcmp(line, "HELP") == 0) {
        Serial.println(F("PING | STATUS? | MODE BLINK|SOLID|OFF | VERSION?"));
        return;
    }

    Serial.println(F("ERR unknown command"));
}

void pollSerial(uint32_t now_ms) {
    while (Serial.available() > 0) {
        const char c = static_cast<char>(Serial.read());
        if (c == '\r') {
            continue;
        }
        if (c == '\n') {
            g_line[g_line_length] = '\0';
            handleCommand(g_line, now_ms);
            g_line_length = 0U;
            continue;
        }
        if (g_line_length < (kLineCapacity - 1U)) {
            g_line[g_line_length++] = c;
        } else {
            /* Drop an over-long line instead of overflowing the buffer. */
            g_line_length = 0U;
            Serial.println(F("ERR line too long"));
        }
    }
}

} // namespace

void setup() {
    pinMode(kLedPin, OUTPUT);
    pinMode(kButtonPin, INPUT_PULLUP);

    Serial.begin(115200);
    g_controller.begin(millis());

    Serial.print(F("BOOT version="));
    Serial.println(F(FW_VERSION));
    Serial.println(F("READY"));
}

void loop() {
    const uint32_t now_ms = millis();
    const bool button_pressed = (digitalRead(kButtonPin) == LOW);

    g_controller.update(now_ms, button_pressed);
    digitalWrite(kLedPin, g_controller.ledOn() ? HIGH : LOW);

    pollSerial(now_ms);

    if ((now_ms - g_last_status_ms) >= kStatusPeriodMs) {
        printStatus(now_ms);
        g_last_status_ms = now_ms;
    }
}
