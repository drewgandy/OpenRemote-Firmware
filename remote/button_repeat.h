#pragma once

/*
  Hold-to-repeat timing for physical buttons bound to network commands
  (Home Assistant, Homebridge and MQTT).

  Three levels, the most specific one winning:
    button on a page  ->  the device the command runs from  ->  system

  A level that does not override holds zeros. An override always sets both the
  delay and the interval. Whether a button repeats at all is the button's own
  "Repeat while held", under the system switch; none of that is decided here.

  IR, RF and Bluetooth repeats keep their own settings and do not use this.

  No Arduino dependencies, so tools/button_repeat_test builds it on a computer.
*/

#include <stdint.h>

static const uint16_t NET_REPEAT_DELAY_MIN_MS = 100;
static const uint16_t NET_REPEAT_DELAY_MAX_MS = 2000;
static const uint16_t NET_REPEAT_DELAY_DEFAULT_MS = 500;
static const uint16_t NET_REPEAT_INTERVAL_MIN_MS = 100;
static const uint16_t NET_REPEAT_INTERVAL_MAX_MS = 2000;
static const uint16_t NET_REPEAT_INTERVAL_DEFAULT_MS = 300;
// A pause after each send returns, so the loop reads the keys and draws a frame
// even when the server is slower than the interval.
static const uint16_t NET_REPEAT_REST_MS = 40;
// A release that never arrives must not leave the volume climbing for ever.
static const uint32_t NET_REPEAT_MAX_HOLD_MS = 15000UL;

struct RepeatTiming {
  uint16_t delayMs;
  uint16_t intervalMs;
};

inline uint16_t clampRepeatMs(long value, uint16_t minimum, uint16_t maximum) {
  if (value < (long)minimum) return minimum;
  if (value > (long)maximum) return maximum;
  return (uint16_t)value;
}

inline bool repeatTimingSet(const RepeatTiming &timing) {
  return timing.delayMs != 0 && timing.intervalMs != 0;
}

// An override as read from the config. Unless both values are present and
// positive there is no override.
inline RepeatTiming repeatOverride(long delayMs, long intervalMs) {
  RepeatTiming timing = {0, 0};
  if (delayMs <= 0 || intervalMs <= 0) return timing;
  timing.delayMs = clampRepeatMs(delayMs, NET_REPEAT_DELAY_MIN_MS,
                                 NET_REPEAT_DELAY_MAX_MS);
  timing.intervalMs = clampRepeatMs(intervalMs, NET_REPEAT_INTERVAL_MIN_MS,
                                    NET_REPEAT_INTERVAL_MAX_MS);
  return timing;
}

inline RepeatTiming resolveRepeatTiming(const RepeatTiming &system,
                                        const RepeatTiming &device,
                                        const RepeatTiming &button) {
  if (repeatTimingSet(button)) return button;
  if (repeatTimingSet(device)) return device;
  return system;
}

/*
  When the next send is due: `waitMs` after the previous send began (the press,
  for the first repeat), but never sooner than the rest after it returned. The
  comparison survives millis() wrapping.
*/
inline uint32_t nextRepeatDueMs(uint32_t startedMs, uint32_t finishedMs,
                                uint16_t waitMs) {
  uint32_t due = startedMs + waitMs;
  uint32_t earliest = finishedMs + NET_REPEAT_REST_MS;
  return (int32_t)(due - earliest) > 0 ? due : earliest;
}
