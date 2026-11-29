// c++ -std=c++17 -Wall -I../../shared test.cpp -o /tmp/ha_relay_test && /tmp/ha_relay_test
#include <cassert>
#include <cstdio>
#include <string>
#include "openremote_ha_relay.h"

static std::string body(const char *entity, const char *service, const char *key,
                        uint8_t kind, const char *text, float value) {
  EspNowHaCall2Packet p;
  assert(haRelayPack(p, entity, service, key, kind, text, value));
  char out[HA_RELAY_BODY_MAX];
  assert(haRelayBody(p, out, sizeof(out)));
  return out;
}

int main() {
  assert(body("remote.den", "remote.send_command", "command", HA_RELAY_TEXT, "home", 0) ==
         "{\"entity_id\":\"remote.den\",\"command\":\"home\"}");
  assert(body("media_player.a", "media_player.volume_mute", "is_volume_muted", HA_RELAY_TRUE, nullptr, 0) ==
         "{\"entity_id\":\"media_player.a\",\"is_volume_muted\":true}");
  assert(body("media_player.a", "media_player.volume_mute", "is_volume_muted", HA_RELAY_FALSE, nullptr, 0) ==
         "{\"entity_id\":\"media_player.a\",\"is_volume_muted\":false}");
  assert(body("cover.a", "cover.set_cover_position", "position", HA_RELAY_NUMBER, nullptr, 60) ==
         "{\"entity_id\":\"cover.a\",\"position\":60.00}");
  assert(body("media_player.a", "media_player.volume_down", "", HA_RELAY_NONE, nullptr, 0) ==
         "{\"entity_id\":\"media_player.a\"}");
  assert(body("media_player.a", "media_player.select_source", "source", HA_RELAY_TEXT, "A \"B\" \\ C\n", 0) ==
         "{\"entity_id\":\"media_player.a\",\"source\":\"A \\\"B\\\" \\\\ C\\u000a\"}");

  // Anything that would be cut short is refused, never truncated.
  EspNowHaCall2Packet p;
  std::string long64(64, 'e'), long80(80, 't'), ok79(79, '\x01');
  assert(!haRelayPack(p, long64.c_str(), "a.b", "", HA_RELAY_NONE, nullptr, 0));
  assert(!haRelayPack(p, "a.b", "a.b", "k", HA_RELAY_TEXT, long80.c_str(), 0));
  assert(!haRelayPack(p, "", "a.b", "", HA_RELAY_NONE, nullptr, 0));
  // The worst case still fits the dock's body buffer.
  std::string e(63, '\x01'), k(23, '\x01');
  body(e.c_str(), "a.b", k.c_str(), HA_RELAY_TEXT, ok79.c_str(), 0);
  assert(sizeof(EspNowHaCall2Packet) <= 250);  // one ESP-NOW frame

  assert(!haRelayDockSupportsCall2(""));
  assert(!haRelayDockSupportsCall2("1.84"));
  assert(!haRelayDockSupportsCall2("1.83.9"));
  assert(haRelayDockSupportsCall2("1.84.1"));
  assert(haRelayDockSupportsCall2("1.84.2"));
  assert(haRelayDockSupportsCall2("1.85"));
  assert(haRelayDockSupportsCall2("2.0"));
  puts("ha_relay_test: all passed");
}
