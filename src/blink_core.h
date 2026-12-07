/******************************************************************************
 * BlinkOps -- platform-independent application logic.
 *
 * This file deliberately contains no Arduino headers.  That is what makes it
 * testable on the host in a few milliseconds, instead of on the target.
 ******************************************************************************/

#ifndef BLINK_CORE_H
#define BLINK_CORE_H

#include <stddef.h>
#include <stdint.h>

namespace blink {

enum class Mode : uint8_t {
    Blink = 0,
    Solid = 1,
    Off = 2,
};

class Controller {
  public:
    static const uint32_t kDefaultBlinkPeriodMs = 1000U;
    static const uint32_t kDefaultDebounceMs = 30U;

    void begin(uint32_t now_ms);

    /* Call this from loop() with the raw (active-high) button state. */
    void update(uint32_t now_ms, bool raw_button_pressed);

    /* Used by the serial command handler and by the button state machine. */
    void setMode(Mode mode, uint32_t now_ms);

    Mode mode() const { return mode_; }
    bool ledOn() const { return led_on_; }

    static const char *modeName(Mode mode);
    static bool parseMode(const char *text, Mode *mode);

    /* Formats "STATUS mode=BLINK led=1 uptime_ms=1234 version=dev". */
    size_t formatStatus(char *out, size_t out_size, uint32_t now_ms,
                        const char *version) const;

  private:
    Mode mode_ = Mode::Blink;
    bool led_on_ = false;

    bool last_raw_button_ = false;
    bool stable_button_ = false;
    uint32_t last_button_change_ms_ = 0U;

    uint32_t last_toggle_ms_ = 0U;
    uint32_t blink_period_ms_ = kDefaultBlinkPeriodMs;
};

} // namespace blink

#endif /* BLINK_CORE_H */
