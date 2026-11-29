#pragma once
/*
  Home Assistant calls relayed through the dock, version 2.

  The first call packet ("ORAH") carries at most one number, so anything with
  text (select_source, a Roku key) or true/false (mute) had to leave over the
  remote's own Wi-Fi. This one carries every kind of value. It is understood by
  dock firmware 1.84.1 and later; an older dock ignores it, so the remote only
  sends it to a dock that has reported a new enough version.

  Plain C++ with no Arduino types: compiled into both firmwares and into
  tools/ha_relay_test.
*/
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const uint32_t ESPNOW_HA_CALL2_MAGIC = 0x4F524832UL;  // "ORH2"

enum : uint8_t {
  HA_RELAY_NONE = 0,
  HA_RELAY_NUMBER = 1,
  HA_RELAY_TEXT = 2,
  HA_RELAY_TRUE = 3,
  HA_RELAY_FALSE = 4
};

struct __attribute__((packed)) EspNowHaCall2Packet {
  uint32_t magic;
  uint8_t kind;
  float dataValue;
  char entityId[64];
  char service[40];
  char dataKey[24];
  char dataText[80];
};
static_assert(sizeof(EspNowHaCall2Packet) == 217, "HA call 2 layout changed");

// Room for the longest body: every text character escaped as \u00XX.
static const size_t HA_RELAY_BODY_MAX = 6 * (64 + 24 + 80) + 64;

inline bool haRelayFits(const char *text, size_t room) {
  return !text || strlen(text) < room;
}

/* Fills the packet. False if anything would be cut short - the caller must
   then send the command itself rather than send something different. */
inline bool haRelayPack(EspNowHaCall2Packet &packet, const char *entityId,
                        const char *service, const char *dataKey, uint8_t kind,
                        const char *dataText, float dataValue) {
  if (!entityId || !entityId[0] || !service || !service[0]) return false;
  if (!haRelayFits(entityId, sizeof(packet.entityId)) ||
      !haRelayFits(service, sizeof(packet.service)) ||
      !haRelayFits(dataKey, sizeof(packet.dataKey))) return false;
  if (kind == HA_RELAY_TEXT && !haRelayFits(dataText, sizeof(packet.dataText))) return false;
  memset(&packet, 0, sizeof(packet));
  packet.magic = ESPNOW_HA_CALL2_MAGIC;
  packet.kind = (dataKey && dataKey[0]) ? kind : (uint8_t)HA_RELAY_NONE;
  packet.dataValue = dataValue;
  strcpy(packet.entityId, entityId);
  strcpy(packet.service, service);
  if (dataKey) strcpy(packet.dataKey, dataKey);
  if (kind == HA_RELAY_TEXT && dataText) strcpy(packet.dataText, dataText);
  return true;
}

inline bool haRelayAppend(char *out, size_t room, size_t &used, const char *text) {
  size_t length = strlen(text);
  if (used + length + 1 > room) return false;
  memcpy(out + used, text, length + 1);
  used += length;
  return true;
}

inline bool haRelayAppendString(char *out, size_t room, size_t &used, const char *text) {
  if (!haRelayAppend(out, room, used, "\"")) return false;
  for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
    char piece[8];
    if (*p == '"' || *p == '\\') snprintf(piece, sizeof(piece), "\\%c", *p);
    else if (*p < 0x20) snprintf(piece, sizeof(piece), "\\u%04x", (unsigned)*p);
    else snprintf(piece, sizeof(piece), "%c", *p);
    if (!haRelayAppend(out, room, used, piece)) return false;
  }
  return haRelayAppend(out, room, used, "\"");
}

/* The REST body for a received packet. The packet's strings must already be
   NUL terminated. */
inline bool haRelayBody(const EspNowHaCall2Packet &packet, char *out, size_t room) {
  size_t used = 0;
  if (!haRelayAppend(out, room, used, "{\"entity_id\":") ||
      !haRelayAppendString(out, room, used, packet.entityId)) return false;
  if (packet.dataKey[0] && packet.kind != HA_RELAY_NONE) {
    if (!haRelayAppend(out, room, used, ",") ||
        !haRelayAppendString(out, room, used, packet.dataKey) ||
        !haRelayAppend(out, room, used, ":")) return false;
    if (packet.kind == HA_RELAY_TEXT) {
      if (!haRelayAppendString(out, room, used, packet.dataText)) return false;
    } else if (packet.kind == HA_RELAY_TRUE || packet.kind == HA_RELAY_FALSE) {
      if (!haRelayAppend(out, room, used,
                         packet.kind == HA_RELAY_TRUE ? "true" : "false")) return false;
    } else if (packet.kind == HA_RELAY_NUMBER) {
      char number[24];
      snprintf(number, sizeof(number), "%.2f", (double)packet.dataValue);
      if (!haRelayAppend(out, room, used, number)) return false;
    } else {
      return false;
    }
  }
  return haRelayAppend(out, room, used, "}");
}

/* True for dock version "1.84.1" and anything later. */
inline bool haRelayDockSupportsCall2(const char *version) {
  int major = 0, minor = 0, patch = 0;
  if (!version || sscanf(version, "%d.%d.%d", &major, &minor, &patch) < 2) return false;
  if (major != 1) return major > 1;
  if (minor != 84) return minor > 84;
  return patch >= 1;
}
