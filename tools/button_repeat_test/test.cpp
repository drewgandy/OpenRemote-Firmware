// Host test for remote/button_repeat.h:
//   g++ -std=c++17 -Wall -Wextra -I../../remote test.cpp -o /tmp/button_repeat_test && /tmp/button_repeat_test
#include <cassert>
#include <cstdio>
#include "button_repeat.h"

static bool same(RepeatTiming a, RepeatTiming b) {
  return a.delayMs == b.delayMs && a.intervalMs == b.intervalMs;
}

int main() {
  RepeatTiming none = {0, 0};
  RepeatTiming system = {500, 300};
  RepeatTiming device = repeatOverride(700, 250);
  RepeatTiming button = repeatOverride(200, 150);

  // The most specific level wins: button, then device, then system.
  assert(same(resolveRepeatTiming(system, none, none), system));
  assert(same(resolveRepeatTiming(system, device, none), device));
  assert(same(resolveRepeatTiming(system, device, button), button));
  assert(same(resolveRepeatTiming(system, none, button), button));

  // An override needs both values; anything else inherits.
  assert(!repeatTimingSet(repeatOverride(0, 0)));
  assert(!repeatTimingSet(repeatOverride(500, 0)));
  assert(!repeatTimingSet(repeatOverride(0, 300)));
  assert(!repeatTimingSet(repeatOverride(-1, 300)));

  // Out-of-range values are pulled into range, including huge ones that
  // would wrap if narrowed first.
  assert(same(repeatOverride(1, 1), {100, 100}));
  assert(same(repeatOverride(99999, 65537), {2000, 2000}));
  assert(same(repeatOverride(325, 175), {325, 175}));

  // A fast server: the next send is timed from when the last one began.
  assert(nextRepeatDueMs(1000, 1080, 300) == 1300);
  // A slow one: the send returns after the interval, so rest first.
  assert(nextRepeatDueMs(1000, 1450, 300) == 1450 + NET_REPEAT_REST_MS);
  // Just inside the rest period.
  assert(nextRepeatDueMs(1000, 1280, 300) == 1280 + NET_REPEAT_REST_MS);
  // millis() wrapping between the start and the end of a send.
  assert(nextRepeatDueMs(0xFFFFFF00u, 0x00000000u, 300) ==
         (uint32_t)(0xFFFFFF00u + 300u));
  assert(nextRepeatDueMs(0xFFFFFF00u, 0x00000100u, 300) ==
         (uint32_t)(0x00000100u + NET_REPEAT_REST_MS));

  // Defaults sit inside their own limits.
  assert(NET_REPEAT_DELAY_DEFAULT_MS >= NET_REPEAT_DELAY_MIN_MS &&
         NET_REPEAT_DELAY_DEFAULT_MS <= NET_REPEAT_DELAY_MAX_MS);
  assert(NET_REPEAT_INTERVAL_DEFAULT_MS >= NET_REPEAT_INTERVAL_MIN_MS &&
         NET_REPEAT_INTERVAL_DEFAULT_MS <= NET_REPEAT_INTERVAL_MAX_MS);

  puts("button_repeat: all tests passed");
  return 0;
}
