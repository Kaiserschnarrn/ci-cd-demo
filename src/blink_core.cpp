#include "blink_core.h"

#include <stdio.h>
#include <string.h>

namespace blink {

namespace {
Mode nextMode(Mode mode) {
    switch (mode) {
    case Mode::Blink:
        return Mode::Solid;
    case Mode::Solid:
        return Mode::Off;
    case Mode::Off:
    default:
        return Mode::Blink;
    }
}
} // namespace

void Controller::begin(uint32_t now_ms) {
    mode_ = Mode::Blink;
    led_on_ = false;
    last_raw_button_ = false;
    stable_button_ = false;
    last_button_change_ms_ = now_ms;
    last_toggle_ms_ = now_ms;
}

void Controller::setMode(Mode mode, uint32_t now_ms) {
    mode_ = mode;
    last_toggle_ms_ = now_ms;

    switch (mode_) {
    case Mode::Solid:
        led_on_ = true;
        break;
    case Mode::Off:
        led_on_ = false;
        break;
    case Mode::Blink:
    default:
        led_on_ = false;
        break;
    }
}

void Controller::update(uint32_t now_ms, bool raw_button_pressed) {
    /* --- debounce the button, then act on a stable press edge ------------ */
    if (raw_button_pressed != last_raw_button_) {
        last_raw_button_ = raw_button_pressed;
        last_button_change_ms_ = now_ms;
    }

    const uint32_t debounce_ms =
        (now_ms - last_button_change_ms_);
    if (debounce_ms >= kDefaultDebounceMs &&
        stable_button_ != last_raw_button_) {
        stable_button_ = last_raw_button_;
        if (stable_button_) {
            setMode(nextMode(mode_), now_ms);
        }
    }

    /* --- drive the LED --------------------------------------------------- */
    switch (mode_) {
    case Mode::Solid:
        led_on_ = true;
        break;
    case Mode::Off:
        led_on_ = false;
        break;
    case Mode::Blink:
    default:
        if ((now_ms - last_toggle_ms_) >= blink_period_ms_) {
            led_on_ = !led_on_;
            last_toggle_ms_ = now_ms;
        }
        break;
    }
}

const char *Controller::modeName(Mode mode) {
    switch (mode) {
    case Mode::Blink:
        return "BLINK";
    case Mode::Solid:
        return "SOLID";
    case Mode::Off:
        return "OFF";
    default:
        return "UNKNOWN";
    }
}

bool Controller::parseMode(const char *text, Mode *mode) {
    if (text == NULL || mode == NULL) {
        return false;
    }
    if (strcmp(text, "BLINK") == 0) {
        *mode = Mode::Blink;
        return true;
    }
    if (strcmp(text, "SOLID") == 0) {
        *mode = Mode::Solid;
        return true;
    }
    if (strcmp(text, "OFF") == 0) {
        *mode = Mode::Off;
        return true;
    }
    return false;
}

size_t Controller::formatStatus(char *out, size_t out_size, uint32_t now_ms,
                                const char *version) const {
    if (out == NULL || out_size == 0U) {
        return 0U;
    }
    const int written = snprintf(
        out, out_size, "STATUS mode=%s led=%u uptime_ms=%lu version=%s",
        modeName(mode_), led_on_ ? 1U : 0U, static_cast<unsigned long>(now_ms),
        version != NULL ? version : "unknown");
    if (written < 0) {
        out[0] = '\0';
        return 0U;
    }
    const size_t length = static_cast<size_t>(written);
    return length < out_size ? length : out_size - 1U;
}

} // namespace blink
