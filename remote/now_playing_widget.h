/* ---------------------------------------------------------------------- *
   Now Playing widget

   One widget with two halves, either of which may be left empty:

     - Now playing: the app, title, artwork and position of a player (an
       Apple TV, a Roku, a Chromecast, a TV's own apps).
     - Volume: the volume, mute, input and sound mode of a receiver or TV.

   Each half has a source - where its state comes from - and, separately,
   where its keys go:

     Source        Shows                                            Default keys
     Home Asst.    everything                                       HA services
     MQTT          whatever the topics carry (JSON or per field)    none
     Homebridge    power, play state, input, mute, volume 0-100     characteristic writes
     Chromecast    title, artwork, position (the dock's Media feed) none
     None          only what the remote can remember (IR)           none

   "Keys send to" picks any device in WebConfig - IR, Home Assistant, MQTT,
   Homebridge, Bluetooth - and maps each key to one of its commands, so an
   IR-only receiver still gets working volume, mute and input keys. With
   keys mapped they always win over the source's defaults.

   Each half labels its own source, so it is always clear what a key press
   will control. A volume key for the chosen receiver pressed anywhere on
   the remote shows a short pop-up, for receivers that cannot draw their
   own on-screen display over a 4K picture.

   Configuration is global, like every library widget: there is one remote
   per room, so the players are pinned rather than following the page.

   Home Assistant and Homebridge are polled directly while the widget (or
   the pop-up) is on screen and the display is awake; MQTT arrives on the
   remote's subscriptions (or the dock's, for short values); Chromecast
   comes from the dock exactly as it does for the Media widget.

   Included from OpenRemote_1.0.ino after the widget helpers it uses.
 * ---------------------------------------------------------------------- */
#pragma once

static const uint8_t NP_MAX_LIST = 24;
static const uint8_t NP_LIST_TEXT = 40;   // "STEREO (Front 2 Speakers Only)" fits
static const int16_t NP_ART_SIZE = 96;

enum NpSourceType : uint8_t {
  NP_SRC_NONE = 0,
  NP_SRC_HA = 1,
  NP_SRC_MQTT = 2,
  NP_SRC_HOMEBRIDGE = 3,
  NP_SRC_CAST = 4
};

/* What an MQTT source can carry. In JSON mode each entry is the key (or
   dotted path) inside the state topic's payload; otherwise each entry is a
   topic of its own. Names match WebConfig's. */
enum NpMqttField : uint8_t {
  NPF_STATE, NPF_TITLE, NPF_ARTIST, NPF_APP, NPF_POSITION, NPF_DURATION,
  NPF_VOLUME, NPF_MUTED, NPF_SOURCE, NPF_SOUND_MODE, NPF_PICTURE, NPF_SOURCES,
  NPF_COUNT
};
static const char *const NP_MQTT_FIELD_KEYS[NPF_COUNT] = {
  "state", "title", "artist", "app", "position", "duration", "volume", "muted",
  "source", "soundMode", "picture", "sources"
};

/* The keys a half can map to another device's commands. */
enum NpKey : uint8_t {
  NPK_VOLUME_UP, NPK_VOLUME_DOWN, NPK_MUTE, NPK_POWER_ON, NPK_POWER_OFF,
  NPK_PLAY_PAUSE, NPK_NEXT, NPK_PREVIOUS, NPK_COUNT
};
static const char *const NP_KEY_NAMES[NPK_COUNT] = {
  "volumeUp", "volumeDown", "mute", "powerOn", "powerOff", "playPause", "next", "previous"
};

enum NpVolumeScale : uint8_t { NP_SCALE_UNIT = 0, NP_SCALE_PERCENT = 1, NP_SCALE_DB = 2 };

struct NpSourceSettings {
  uint8_t type;                        // NpSourceType
  char device[48];                     // the WebConfig device this half is, or empty
  char entity[64];                     // Home Assistant media_player
  char accessory[72];                  // Homebridge service uniqueId
  char mqttJsonTopic[96];              // empty: one topic per field
  char mqttFields[NPF_COUNT][80];
  uint8_t volumeScale;                 // NpVolumeScale, for MQTT
  char name[40];                       // shown in place of the source's own name
  char keysDevice[48];                 // a WebConfig device id, or empty
  char keys[NPK_COUNT][48];            // that device's command ids
  char inputs[NP_MAX_LIST][48];        // its input commands, in order
  uint8_t inputCount;
};

/*
  One named Now Playing widget ("Deck TV", "Deck Music"), created once in
  WebConfig's widget library and placed on any number of pages. "Now playing
  from" may list several sources - AirPlay through the receiver and a
  Chromecast, say - and the widget shows whichever is playing.
*/
static const uint8_t NP_MAX_SETUPS = 8;
static const uint8_t NP_MAX_MEDIA = 3;

struct NpSetup {
  char id[24];
  char name[32];
  NpSourceSettings media[NP_MAX_MEDIA];
  uint8_t mediaCount;
  NpSourceSettings volume;   // "Audio from"
  bool hideAudioLabel;   // the audio section shows no name or input, just the level
  bool allowInput;       // the input grid is shown and usable
  bool allowSoundMode;   // the sound-mode grid is shown and usable
  bool volumeDb;         // dB rather than percent
  float dbOffset;        // dB = volume_level x 100 + dbOffset (Denon: -80)
  bool volumePopup;      // pop-up on any page when a volume key is pressed
  bool artwork;          // download and show artwork
};

/* Defaults must match defaultNowPlayingSetup() in WebConfig. */
static void npDefaultSetup(NpSetup &setup) {
  memset(&setup, 0, sizeof(setup));
  setup.allowInput = true;
  setup.allowSoundMode = true;
  setup.volumeDb = true;
  setup.dbOffset = -80.0f;
  setup.volumePopup = true;
  setup.artwork = true;
}

struct NpEntityState {
  bool valid;            // the last read succeeded
  char entity[64];       // which entity this was read from
  char state[16];        // playing, paused, idle, standby, on, off, unavailable
  char friendly[40];
  char app[32];
  char title[96];
  char subtitle[72];
  char source[40];
  char soundMode[40];    // as shown: sound_mode_raw when offered
  char soundModeSelected[40];   // sound_mode, for highlighting the picker
  char picture[200];     // entity_picture, as Home Assistant reports it
  uint32_t supported;    // supported_features
  float volume;
  bool hasVolume;
  bool muted;
  bool hasPosition;
  uint32_t position;     // seconds, true at positionAtMs
  uint32_t duration;
  uint32_t positionAtMs;
  char sources[NP_MAX_LIST][NP_LIST_TEXT];
  int32_t sourceIds[NP_MAX_LIST];   // Homebridge input identifiers
  uint8_t sourceCount;
  uint8_t hbPower;       // Homebridge: 1 "Active", 2 "On", 0 neither
  bool hasPlayState;     // the source reports playing/paused at all
  bool guessed;          // state remembered by the remote, not reported
  bool hbInputsLoaded;   // Homebridge input names fetched
  char soundModes[NP_MAX_LIST][NP_LIST_TEXT];
  uint8_t soundModeCount;
  uint32_t listHash;     // changes when either list changes
};

/* What one named widget knows right now: every source's state, which media
   source it is showing, its read schedule and its artwork. */
struct NpRuntime {
  NpEntityState media[NP_MAX_MEDIA];
  NpEntityState volume;
  uint8_t shown;          // the media source on screen
  uint8_t lastPlayed;     // the last one seen playing; 0xFF none yet
  uint32_t pollNextMs;
  uint8_t pollTurn;
  uint8_t pollOther;      // round robin over the sources not on screen
  uint32_t refreshMediaAtMs;
  uint32_t refreshVolumeAtMs;
  uint32_t refreshVolumeLateMs;
  char guessedInput[2][NP_LIST_TEXT];          // IR: [0] media, [1] audio
  char mqttSeen[NP_MAX_MEDIA + 1][NPF_COUNT][48];   // per-field values via the dock
  uint8_t *artPixels;
  lv_img_dsc_t artDescriptor;
  char artKey[200];       // what artPixels shows
  char artFailedKey[200]; // what last failed to download
  uint8_t artFailures;
  uint32_t artRetryAtMs;
};

/*
  The named widgets and their state live in PSRAM: each setup carries up to
  four sources' worth of settings and state, far too much for internal RAM.
  Everything below works on one setup at a time - npUse() points npCur and
  npRt at it - so the faces, keys and readers read as if there were only
  one widget, which is what they were written for.
*/
NpSetup *npSetups = nullptr;
NpRuntime *npRuntimes = nullptr;
uint8_t npSetupCount = 0;
NpSetup *npCur = nullptr;
NpRuntime *npRt = nullptr;
uint8_t npCurIndex = 0;
int8_t npLastShownSetup = -1;   // the named widget most recently on screen

static bool npStorageReady() {
  if (npSetups && npRuntimes && npSetupCount) return true;
  // Always at least one (blank) setup, so npCur is never null.
  size_t setupBytes = sizeof(NpSetup), runtimeBytes = sizeof(NpRuntime);
  npSetups = (NpSetup *)(psramFound() ? ps_calloc(1, setupBytes) : calloc(1, setupBytes));
  npRuntimes = (NpRuntime *)(psramFound() ? ps_calloc(1, runtimeBytes) : calloc(1, runtimeBytes));
  if (!npSetups || !npRuntimes) {
    free(npSetups); free(npRuntimes);
    npSetups = nullptr; npRuntimes = nullptr; npSetupCount = 0;
    return false;
  }
  npDefaultSetup(npSetups[0]);
  npRuntimes[0].lastPlayed = 0xFF;
  npSetupCount = 1;
  npCur = &npSetups[0];
  npRt = &npRuntimes[0];
  npCurIndex = 0;
  return true;
}

/* Makes setup `index` the one everything below acts on. */
static bool npUse(uint8_t index) {
  if (!npStorageReady()) return false;
  if (index >= npSetupCount) index = 0;
  npCurIndex = index;
  npCur = &npSetups[index];
  npRt = &npRuntimes[index];
  if (npRt->shown >= max((uint8_t)1, npCur->mediaCount)) npRt->shown = 0;
  return true;
}

/* The current setup, its shown media source and their state. */
#define npSettings (*npCur)
#define npCurMedia (npCur->media[npRt->shown])
#define npMedia (npRt->media[npRt->shown])
#define npVolume (npRt->volume)
#define npPollNextMs (npRt->pollNextMs)
#define npPollTurn (npRt->pollTurn)
#define npRefreshMediaAtMs (npRt->refreshMediaAtMs)
#define npRefreshVolumeAtMs (npRt->refreshVolumeAtMs)
#define npRefreshVolumeLateMs (npRt->refreshVolumeLateMs)
#define npArtPixels (npRt->artPixels)
#define npArtDescriptor (npRt->artDescriptor)
#define npArtKey (npRt->artKey)
#define npArtFailedKey (npRt->artFailedKey)
#define npArtFailures (npRt->artFailures)
#define npArtRetryAtMs (npRt->artRetryAtMs)

/* One scratch copy for every reader - they all run on the loop, one at a
   time - kept static because two lists of names are too big for the loop
   task's stack, and shared because internal RAM is scarce. */
NpEntityState npScratch = {};

/* Home Assistant's media_player feature bits that matter here. */
static const uint32_t NP_FEATURE_SEEK = 2;
static const uint32_t NP_FEATURE_TURN_ON = 128;

bool npDirty = false;

/* The volume pop-up. */
lv_obj_t *npPopup = nullptr;
lv_obj_t *npPopupName = nullptr;
lv_obj_t *npPopupValue = nullptr;
lv_obj_t *npPopupFill = nullptr;
uint32_t npPopupUntilMs = 0;
uint8_t npPopupSetupIndex = 0;   // whose audio the pop-up shows
static const int NP_POPUP_TRACK = 176;

/* A button press, run from the loop rather than inside the LVGL callback. */
enum NpAction : uint8_t {
  NP_ACT_NONE = 0,
  NP_ACT_PLAY_PAUSE,
  NP_ACT_BACK,
  NP_ACT_FORWARD,
  NP_ACT_VOLUME_DOWN,
  NP_ACT_VOLUME_UP,
  NP_ACT_MUTE,
  NP_ACT_VOLUME_POWER,
  NP_ACT_MEDIA_POWER,
  NP_ACT_SOURCE,
  NP_ACT_SOUND_MODE,
  NP_ACT_SHOW_RECEIVER,
  NP_ACT_SHOW_MEDIA
};
volatile uint8_t npPendingAction = NP_ACT_NONE;
volatile uint8_t npPendingIndex = 0;
volatile uint8_t npPendingSetup = 0;

/* Which face a widget draws, chosen from its height. */
enum NpLayout : uint8_t {
  NP_LAYOUT_SLIM = 0,    // 1 row, 224x44
  NP_LAYOUT_TWO,         // 2 rows, 224x96
  NP_LAYOUT_THREE,       // 3 rows, 224x148
  NP_LAYOUT_FULL         // 4-5 rows (224x200, 224x252) or the expanded view
};

struct NowPlayingUi {
  uint8_t setup;         // which named widget this face draws
  uint8_t layout;        // NpLayout
  bool expanded;         // in the expanded overlay rather than on the page
  bool slim;
  bool hasMedia;
  bool hasVolume;
  int16_t width;
  int16_t height;
  // Now playing
  lv_obj_t *mediaPanel;
  lv_obj_t *artBox;
  lv_obj_t *art;
  lv_obj_t *artGlyph;
  lv_obj_t *tag;
  lv_obj_t *title;
  lv_obj_t *subtitle;
  lv_obj_t *track;
  lv_obj_t *fill;
  lv_obj_t *left;
  lv_obj_t *right;
  lv_obj_t *stateGlyph;
  int16_t trackWidth;
  int16_t artSize;
  const void *artShown;
  // Transport (expanded)
  lv_obj_t *transport;
  lv_obj_t *playLabel;
  lv_obj_t *backLabel;
  lv_obj_t *forwardLabel;
  lv_obj_t *mediaPowerBtn;
  // Two- and three-row faces reflow when artwork or a position appears.
  int8_t flowArt;        // -1 not laid out yet
  int8_t flowTimed;
  // Volume strip / row
  lv_obj_t *volIcon;
  lv_obj_t *volDetail;   // input and sound mode, under the name (2-3 rows)
  lv_obj_t *volLabel;
  lv_obj_t *volValue;
  lv_obj_t *volKeys;      // - mute + Receiver (expanded)
  lv_obj_t *muteLabel;
  lv_obj_t *volPowerBtn;
  lv_obj_t *receiverBtn;
  // Receiver panel (expanded)
  lv_obj_t *rxPanel;
  lv_obj_t *rxName;
  lv_obj_t *rxValue;
  lv_obj_t *rxFill;
  lv_obj_t *rxMuteLabel;
  lv_obj_t *rxKeys;
  lv_obj_t *rxPowerBtn;
  lv_obj_t *rxList;
  lv_obj_t *rxSourceBtns[NP_MAX_LIST];
  lv_obj_t *rxSoundBtns[NP_MAX_LIST];
  lv_obj_t *rxSourceText;   // read-only input line when inputs are locked
  lv_obj_t *rxSoundText;
  uint8_t rxSourceCount;
  uint8_t rxSoundCount;
  uint32_t rxListHash;
  int16_t rxTrackWidth;
  bool rxShown;
};

/* ------------------------------------------------------------ helpers */

static lv_color_t npAccent() { return lvRgb(90, 169, 255); }
static lv_color_t npVolumeColour() { return lvRgb(127, 214, 168); }
static lv_color_t npMutedRed() { return lvRgb(255, 138, 122); }
static lv_color_t npKeyColour() { return lvRgb(36, 48, 63); }

/* A half is in use when it has a source or keys to send. */
static bool npHalfActive(const NpSourceSettings &half) {
  if (half.keysDevice[0]) return true;
  switch (half.type) {
    case NP_SRC_HA: return half.entity[0] != '\0';
    case NP_SRC_HOMEBRIDGE: return half.accessory[0] != '\0';
    case NP_SRC_MQTT: {
      if (half.mqttJsonTopic[0]) return true;
      for (uint8_t i = 0; i < NPF_COUNT; i++) if (half.mqttFields[i][0]) return true;
      return false;
    }
    case NP_SRC_CAST: return true;
    default: return false;
  }
}

bool nowPlayingConfigured() {
  return npHalfActive(npCurMedia) || npHalfActive(npSettings.volume);
}

static const char *npHalfName(const NpSourceSettings &half, const NpEntityState &s,
                              const char *fallback) {
  if (half.name[0]) return half.name;
  if (s.friendly[0]) return s.friendly;
  if (half.entity[0]) return half.entity;
  return fallback;
}

static bool npStateIs(const NpEntityState &s, const char *value) {
  return s.valid && strcmp(s.state, value) == 0;
}

static bool npIsOff(const NpEntityState &s) {
  return !s.valid || npStateIs(s, "off") || npStateIs(s, "standby") ||
         npStateIs(s, "unavailable") || npStateIs(s, "unknown");
}

static bool npIsPlaying(const NpEntityState &s) {
  return npStateIs(s, "playing") || npStateIs(s, "buffering");
}

static uint32_t npFnv(uint32_t hash, const char *text) {
  for (const char *c = text; c && *c; c++) {
    hash ^= (uint8_t)*c;
    hash *= 16777619UL;
  }
  return hash;
}

/* Seconds since 1970 for a Home Assistant timestamp, which is always UTC:
   "2026-11-26T14:00:00.123456+00:00". 0 when it does not parse. */
static time_t npParseUtc(const char *text) {
  if (!text || strlen(text) < 19) return 0;
  int year, month, day, hour, minute, second;
  if (sscanf(text, "%4d-%2d-%2dT%2d:%2d:%2d", &year, &month, &day, &hour, &minute,
             &second) != 6) return 0;
  // Days from the civil date (Howard Hinnant's algorithm).
  year -= month <= 2;
  int era = (year >= 0 ? year : year - 399) / 400;
  unsigned yoe = (unsigned)(year - era * 400);
  unsigned doy = (153U * (unsigned)(month + (month > 2 ? -3 : 9)) + 2U) / 5U + (unsigned)day - 1U;
  unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
  long days = (long)era * 146097L + (long)doe - 719468L;
  time_t result = (time_t)days * 86400 + hour * 3600 + minute * 60 + second;
  // A +hh:mm / -hh:mm suffix, should Home Assistant ever send one.
  const char *zone = text + 19;
  while (*zone && *zone != '+' && *zone != '-' && *zone != 'Z') zone++;
  if (*zone == '+' || *zone == '-') {
    int zh = 0, zm = 0;
    if (sscanf(zone + 1, "%2d:%2d", &zh, &zm) >= 1) {
      long offset = zh * 3600L + zm * 60L;
      result += *zone == '+' ? -offset : offset;
    }
  }
  return result;
}

uint32_t npMediaPosition() {
  const NpEntityState &s = npMedia;
  if (!s.hasPosition) return 0;
  uint32_t position = s.position;
  if (npIsPlaying(s)) position += (millis() - s.positionAtMs) / 1000U;
  if (s.duration && position > s.duration) position = s.duration;
  return position;
}

/* "-32 dB", "-32.5 dB", "45%", or "--". */
void npFormatVolume(char *out, size_t size, const NpEntityState &s) {
  if (!s.hasVolume) { snprintf(out, size, "--"); return; }
  if (npSettings.volumeDb) {
    float db = s.volume * 100.0f + npSettings.dbOffset;
    float rounded = roundf(db * 2.0f) / 2.0f;   // receivers step in 0.5 dB
    if (fabsf(rounded - roundf(rounded)) < 0.01f) snprintf(out, size, "%d dB", (int)roundf(rounded));
    else snprintf(out, size, "%.1f dB", rounded);
  } else {
    snprintf(out, size, "%d%%", (int)roundf(s.volume * 100.0f));
  }
}

/*
  Copies player text for the faces. The widget's Montserrat faces carry
  Latin-1, Latin Extended-A, curly quotes, dashes, the ellipsis and the euro
  sign (lv_font_montserrat_NN_latin.c), so those stay as they are - "LÉON"
  rather than "L?ON". Anything else goes through copyDisplayTextAscii(), which
  folds what it can and marks the rest with "?". A character is never split
  when the destination fills up.
*/
static void npCopyText(const char *source, char *destination, size_t size) {
  if (!destination || !size) return;
  destination[0] = '\0';
  if (!source) return;
  size_t out = 0;
  const uint8_t *p = (const uint8_t *)source;
  while (*p && out + 1 < size) {
    size_t length = 1;
    bool keep = false;
    if (*p < 0x80) {
      keep = *p >= 0x20;
    } else if ((p[0] == 0xC2 && p[1] >= 0xA1 && p[1] <= 0xBF) || p[0] == 0xC3 ||
               (p[0] == 0xC4 && p[1] >= 0x80 && p[1] <= 0xBF) ||
               (p[0] == 0xC5 && p[1] >= 0x80 && p[1] <= 0xBF)) {
      length = 2;
      keep = (p[1] & 0xC0) == 0x80;
    } else if (p[0] == 0xE2 && p[1] == 0x80 && p[2] &&
               ((p[2] >= 0x93 && p[2] <= 0x94) || (p[2] >= 0x98 && p[2] <= 0x9E) ||
                p[2] == 0xA2 || p[2] == 0xA6)) {
      length = 3;
      keep = true;
    } else if (p[0] == 0xE2 && p[1] == 0x82 && p[2] == 0xAC) {
      length = 3;
      keep = true;
    }
    if (keep) {
      if (out + length >= size) break;
      memcpy(destination + out, p, length);
      out += length;
      p += length;
      continue;
    }
    // One character the faces can't draw: fold it on its own.
    size_t span = 1;
    if ((*p & 0xE0) == 0xC0) span = 2;
    else if ((*p & 0xF0) == 0xE0) span = 3;
    else if ((*p & 0xF8) == 0xF0) span = 4;
    char one[5] = {0};
    for (size_t i = 0; i < span && p[i]; i++) one[i] = (char)p[i];
    char folded[8];
    copyDisplayTextAscii(one, folded, sizeof(folded));
    size_t foldedLength = strlen(folded);
    if (out + foldedLength >= size) break;
    memcpy(destination + out, folded, foldedLength);
    out += foldedLength;
    for (size_t i = 0; i < span && *p; i++) p++;
  }
  destination[out] = '\0';
}

/* --------------------------------------------------------- state reads */

/*
  Reads one media_player over REST, keeping only the attributes this widget
  draws. A receiver's attribute block is small; an Apple TV's is not much
  bigger, and the filter keeps anything else out of memory.
*/
/*
  Fills one state from a Home Assistant /api/states answer. Run on the loop,
  with the answer the background reader fetched (below).
*/
static bool npParseHa(NpEntityState &s, const char *entityId, int status, const String &response,
                      const String &error, bool logFailure) {
  if (!entityId || !entityId[0]) return false;
  if (status < 200 || status >= 300) {
    if (logFailure) Serial.printf("Now Playing: could not read %s - %s\n", entityId, error.c_str());
    if (status == 404) {
      s.valid = false;
      strlcpy(s.entity, entityId, sizeof(s.entity));
      strlcpy(s.state, "unavailable", sizeof(s.state));
      npDirty = true;
    }
    return false;
  }

  JsonDocument filter;
  filter["state"] = true;
  JsonObject a = filter["attributes"].to<JsonObject>();
  const char *keys[] = {
    "friendly_name", "app_name", "source", "source_list", "sound_mode",
    "sound_mode_list", "sound_mode_raw", "media_title", "media_artist",
    "media_album_name", "media_series_title", "media_season", "media_episode",
    "media_channel", "media_duration", "media_position",
    "media_position_updated_at", "entity_picture", "volume_level",
    "is_volume_muted", "supported_features"
  };
  for (const char *key : keys) a[key] = true;
  JsonDocument doc(&psramJsonAllocator);
  if (deserializeJson(doc, response, DeserializationOption::Filter(filter))) return false;

  JsonObjectConst attrs = doc["attributes"].as<JsonObjectConst>();
  NpEntityState &next = npScratch;
  memset(&next, 0, sizeof(next));
  next.valid = true;
  strlcpy(next.entity, entityId, sizeof(next.entity));
  strlcpy(next.state, doc["state"] | "unknown", sizeof(next.state));
  npCopyText(attrs["friendly_name"] | entityId, next.friendly, sizeof(next.friendly));
  // The app only when the player names one. A receiver's input ("NETWORK")
  // is its source, shown beside its name, not in front of the artist.
  npCopyText(attrs["app_name"] | "", next.app, sizeof(next.app));
  npCopyText(attrs["source"] | "", next.source, sizeof(next.source));
  // The processing mode as the receiver names it ("DOLBY ATMOS") when the
  // integration offers it, otherwise the selectable mode.
  const char *rawMode = attrs["sound_mode_raw"] | "";
  npCopyText(rawMode[0] ? rawMode : (attrs["sound_mode"] | ""), next.soundMode,
             sizeof(next.soundMode));
  strlcpy(next.picture, attrs["entity_picture"] | "", sizeof(next.picture));
  next.supported = attrs["supported_features"] | 0;
  if (!attrs["volume_level"].isNull()) {
    next.volume = attrs["volume_level"] | 0.0f;
    next.hasVolume = true;
  }
  next.muted = attrs["is_volume_muted"] | false;

  // A series reads as the show with "S2 · E4 · Episode" under it; anything
  // else as its title with the artist, album or channel under it.
  const char *title = attrs["media_title"] | "";
  const char *series = attrs["media_series_title"] | "";
  const char *channel = attrs["media_channel"] | "";
  const char *artist = attrs["media_artist"] | "";
  const char *album = attrs["media_album_name"] | "";
  char subtitle[160] = "";
  if (series[0]) {
    npCopyText(series, next.title, sizeof(next.title));
    String season = attrs["media_season"].is<const char *>()
      ? String(attrs["media_season"].as<const char *>())
      : (attrs["media_season"].isNull() ? String() : String(attrs["media_season"].as<long>()));
    String episode = attrs["media_episode"].is<const char *>()
      ? String(attrs["media_episode"].as<const char *>())
      : (attrs["media_episode"].isNull() ? String() : String(attrs["media_episode"].as<long>()));
    if (season.length() && episode.length()) {
      snprintf(subtitle, sizeof(subtitle), "S%s E%s%s%s", season.c_str(), episode.c_str(),
               title[0] ? " - " : "", title);
    } else {
      strlcpy(subtitle, title, sizeof(subtitle));
    }
  } else if (title[0]) {
    npCopyText(title, next.title, sizeof(next.title));
    // Singles often carry the title as the album too; don't repeat it
    // ("Moye - And the Band Played Satin Doll" under the same title).
    bool albumRepeats = album[0] && strcasecmp(album, title) == 0;
    if (artist[0] && album[0] && !albumRepeats) snprintf(subtitle, sizeof(subtitle), "%s - %s", artist, album);
    else if (artist[0]) strlcpy(subtitle, artist, sizeof(subtitle));
    else if (channel[0]) strlcpy(subtitle, channel, sizeof(subtitle));
  } else if (channel[0]) {
    npCopyText(channel, next.title, sizeof(next.title));
  }
  npCopyText(subtitle, next.subtitle, sizeof(next.subtitle));

  if (!attrs["media_position"].isNull()) {
    float position = attrs["media_position"] | 0.0f;
    float duration = attrs["media_duration"] | 0.0f;
    next.hasPosition = true;
    next.duration = duration > 0 ? (uint32_t)duration : 0;
    // Home Assistant reports where playback was when it last looked; carry
    // that forward to now if the clock allows, then count locally.
    time_t now = time(nullptr);
    time_t updated = npParseUtc(attrs["media_position_updated_at"] | "");
    if (strcmp(next.state, "playing") == 0 && now > 1700000000 && updated > 0 &&
        now >= updated && now - updated < 6 * 3600) {
      position += (float)(now - updated);
    }
    next.position = position > 0 ? (uint32_t)position : 0;
    if (next.duration && next.position > next.duration) next.position = next.duration;
    next.positionAtMs = millis();
  } else if (!attrs["media_duration"].isNull()) {
    next.duration = (uint32_t)(attrs["media_duration"] | 0.0f);
  }

  uint32_t hash = 2166136261UL;
  for (JsonVariantConst item : attrs["source_list"].as<JsonArrayConst>()) {
    if (next.sourceCount >= NP_MAX_LIST) break;
    npCopyText(item | "", next.sources[next.sourceCount], NP_LIST_TEXT);
    hash = npFnv(hash, next.sources[next.sourceCount]);
    next.sourceCount++;
  }
  hash = npFnv(hash, "|");
  for (JsonVariantConst item : attrs["sound_mode_list"].as<JsonArrayConst>()) {
    if (next.soundModeCount >= NP_MAX_LIST) break;
    npCopyText(item | "", next.soundModes[next.soundModeCount], NP_LIST_TEXT);
    hash = npFnv(hash, next.soundModes[next.soundModeCount]);
    next.soundModeCount++;
  }
  next.listHash = hash;

  // The current sound mode, for highlighting, is the selectable one.
  char selectableMode[40];
  npCopyText(attrs["sound_mode"] | "", selectableMode, sizeof(selectableMode));
  if (!rawMode[0]) strlcpy(next.soundMode, selectableMode, sizeof(next.soundMode));

  // The grid highlights the selectable name; the label shows the receiver's
  // own wording when there is one.
  strlcpy(next.soundModeSelected, selectableMode, sizeof(next.soundModeSelected));

  next.hasPlayState = true;
  bool changed = memcmp(&s, &next, sizeof(next)) != 0;
  s = next;
  if (changed) npDirty = true;
  return true;
}

/* -------------------------------------------------- background reads *
  Home Assistant reads for the faces run on a small task of their own, so a
  slow answer or a Wi-Fi stall never freezes the screen or swallows a tap -
  on the deck, a 10-20 s hang was the loop waiting out HTTP timeouts. The
  loop hands over one entity at a time (npFetchStart) and picks the answer
  up when it is ready (npFetchCollect), filling every state that reads that
  entity. The task touches only the strings below: no LVGL, SD or widget
  state, which belong to the loop.
*/
enum : uint8_t { NP_FETCH_IDLE, NP_FETCH_BUSY, NP_FETCH_DONE };
static volatile uint8_t npFetchState = NP_FETCH_IDLE;
static TaskHandle_t npFetchTask = nullptr;
static bool npFetchTaskFailed = false;
static char npFetchEntity[64];
static String npFetchUrl, npFetchToken;      // written by the loop while idle
static String npFetchBody, npFetchError;     // written by the task while busy
static volatile int npFetchStatus = 0;
static volatile uint32_t npFetchStartedMs = 0, npFetchTookMs = 0;

static void npFetchWorker(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    if (npFetchState != NP_FETCH_BUSY) continue;
    uint32_t started = millis();
    int status = -1;
    String body, error;
    if (WiFi.status() != WL_CONNECTED) {
      error = "Wi-Fi is not connected";
    } else {
      HTTPClient http;
      http.setConnectTimeout(3000);
      http.setTimeout(5000);
      if (!http.begin(npFetchUrl)) {
        error = "Could not reach Home Assistant";
      } else {
        http.addHeader("Authorization", "Bearer " + npFetchToken);
        status = http.GET();
        if (status > 0) body = http.getString();
        http.end();
        if (status <= 0) error = String("Home Assistant did not answer (") + status + ")";
        else if (status == 401 || status == 403) error = "Home Assistant rejected the access token";
        else if (status < 200 || status >= 300) error = String("Home Assistant returned HTTP ") + status;
      }
    }
    npFetchBody = body;
    npFetchError = error;
    npFetchStatus = status;
    npFetchTookMs = millis() - started;
    __sync_synchronize();
    npFetchState = NP_FETCH_DONE;
  }
}

static bool npFetchBusy() { return npFetchState != NP_FETCH_IDLE; }

/* Hands one read to the task. False if one is already under way. */
static bool npFetchStart(const char *entityId) {
  if (npFetchState != NP_FETCH_IDLE || !entityId || !entityId[0]) return false;
  if (!haBaseUrl.length() || !haToken.length()) return false;
  if (!npFetchTask) {
    if (xTaskCreatePinnedToCore(npFetchWorker, "npFetch", 8192, nullptr, 1, &npFetchTask, 0) != pdPASS) {
      npFetchTask = nullptr;
      npFetchTaskFailed = true;
      Serial.println("Now Playing: could not start the background reader; reading on the loop");
      return false;
    }
  }
  strlcpy(npFetchEntity, entityId, sizeof(npFetchEntity));
  npFetchUrl = normaliseHomeAssistantUrl(haBaseUrl) + "/api/states/" + entityId;
  npFetchToken = haToken;
  npFetchStartedMs = millis();
  __sync_synchronize();
  npFetchState = NP_FETCH_BUSY;
  xTaskNotifyGive(npFetchTask);
  return true;
}

static void npPickShown();

/* covers_widget.h reads through the same task. */
void coversHaResult(const char *entity, int status, const String &response, const String &error);

/* Takes a finished read and fills every state that reads that entity. */
static void npFetchCollect() {
  if (npFetchState == NP_FETCH_BUSY) {
    // Logged once if a read is taking a long time, so a hang shows in the log.
    static uint32_t warnedFor = 0;
    uint32_t started = npFetchStartedMs;
    if (started != warnedFor && millis() - started > 6000UL) {
      warnedFor = started;
      Serial.printf("Now Playing: still waiting on %s after %lu ms (Wi-Fi %s, RSSI %d)\n",
                    npFetchEntity, (unsigned long)(millis() - started),
                    WiFi.status() == WL_CONNECTED ? "up" : "down", (int)WiFi.RSSI());
    }
    return;
  }
  if (npFetchState != NP_FETCH_DONE) return;
  __sync_synchronize();
  char entity[64];
  strlcpy(entity, npFetchEntity, sizeof(entity));
  String body = npFetchBody, error = npFetchError;
  int status = npFetchStatus;
  uint32_t took = npFetchTookMs;
  npFetchBody = String();
  npFetchError = String();
  npFetchState = NP_FETCH_IDLE;
  if (took > 1500UL) {
    Serial.printf("Now Playing: reading %s took %lu ms (%s, RSSI %d)\n", entity,
                  (unsigned long)took, status > 0 ? "answered" : error.c_str(), (int)WiFi.RSSI());
  }
  coversHaResult(entity, status, body, error);
  if (!npStorageReady()) return;
  bool logged = false;
  uint8_t keep = npCurIndex;
  for (uint8_t i = 0; i < npSetupCount; i++) {
    npUse(i);
    bool hit = false;
    for (uint8_t m = 0; m < npCur->mediaCount; m++) {
      if (npCur->media[m].type == NP_SRC_HA && !strcmp(npCur->media[m].entity, entity)) {
        npParseHa(npRt->media[m], entity, status, body, error, !logged);
        logged = hit = true;
      }
    }
    if (npCur->volume.type == NP_SRC_HA && !strcmp(npCur->volume.entity, entity)) {
      npParseHa(npRt->volume, entity, status, body, error, !logged);
      logged = hit = true;
    }
    if (hit) npPickShown();
  }
  npUse(keep);
}

/*
  Asks for one entity. The answer arrives through npFetchCollect(), so this
  returns false; it reads on the loop only if the task could not be started.
*/
bool npReadHa(NpEntityState &s, const char *entityId) {
  if (!entityId || !entityId[0]) return false;
  if (!npFetchTaskFailed) {
    npFetchStart(entityId);
    if (!npFetchTaskFailed) return false;
  }
  String response, error;
  int status = homeAssistantRequest("GET", String("/api/states/") + entityId, "",
                                    response, error);
  return npParseHa(s, entityId, status, response, error, true);
}

/* ---------------------------------------------------- other sources *
   Each fills the same NpEntityState the Home Assistant reader does, so the
   faces never need to know where a value came from.
 * ---------------------------------------------------------------------- */

/* "Playing", "PAUSED", "stopped", "ON", "true", "1" ... to the HA vocabulary. */
static void npNormaliseState(const char *raw, char *out, size_t size) {
  char lower[24];
  size_t n = 0;
  for (const char *c = raw ? raw : ""; *c && n < sizeof(lower) - 1; c++) {
    lower[n++] = (char)tolower((unsigned char)*c);
  }
  lower[n] = '\0';
  const char *value = lower;
  if (!strcmp(lower, "play") || !strcmp(lower, "playing")) value = "playing";
  else if (!strcmp(lower, "pause") || !strcmp(lower, "paused")) value = "paused";
  else if (!strcmp(lower, "stop") || !strcmp(lower, "stopped") || !strcmp(lower, "idle")) value = "idle";
  else if (!strcmp(lower, "on") || !strcmp(lower, "true") || !strcmp(lower, "1") ||
           !strcmp(lower, "active")) value = "on";
  else if (!strcmp(lower, "off") || !strcmp(lower, "false") || !strcmp(lower, "0") ||
           !strcmp(lower, "standby") || !strcmp(lower, "inactive")) value = "off";
  else if (!n) value = "on";
  strlcpy(out, value, size);
}

static bool npTruthy(const char *raw) {
  if (!raw) return false;
  return !strcasecmp(raw, "true") || !strcasecmp(raw, "on") || !strcmp(raw, "1") ||
         !strcasecmp(raw, "yes") || !strcasecmp(raw, "muted");
}

/* A volume in the source's own scale to Home Assistant's 0..1. */
static float npScaledVolume(float raw, uint8_t scale) {
  float level = scale == NP_SCALE_PERCENT ? raw / 100.0f
              : scale == NP_SCALE_DB ? (raw - npSettings.dbOffset) / 100.0f
              : raw;
  return constrain(level, 0.0f, 1.0f);
}

/* Applies one field's text value. Lists arrive comma-separated here. */
static void npApplyField(NpEntityState &s, const NpSourceSettings &half, uint8_t field,
                         const char *value) {
  if (!value) value = "";
  switch (field) {
    case NPF_STATE: npNormaliseState(value, s.state, sizeof(s.state)); s.hasPlayState = true; break;
    case NPF_TITLE: npCopyText(value, s.title, sizeof(s.title)); break;
    case NPF_ARTIST: npCopyText(value, s.subtitle, sizeof(s.subtitle)); break;
    case NPF_APP: npCopyText(value, s.app, sizeof(s.app)); break;
    case NPF_POSITION:
      s.position = (uint32_t)max(0.0f, (float)atof(value));
      s.positionAtMs = millis();
      s.hasPosition = true;
      break;
    case NPF_DURATION: s.duration = (uint32_t)max(0.0f, (float)atof(value)); break;
    case NPF_VOLUME:
      if (value[0]) { s.volume = npScaledVolume((float)atof(value), half.volumeScale); s.hasVolume = true; }
      break;
    case NPF_MUTED: s.muted = npTruthy(value); break;
    case NPF_SOURCE: npCopyText(value, s.source, sizeof(s.source)); break;
    case NPF_SOUND_MODE:
      npCopyText(value, s.soundMode, sizeof(s.soundMode));
      strlcpy(s.soundModeSelected, s.soundMode, sizeof(s.soundModeSelected));
      break;
    case NPF_PICTURE: strlcpy(s.picture, value, sizeof(s.picture)); break;
    case NPF_SOURCES: {
      s.sourceCount = 0;
      const char *start = value;
      while (*start && s.sourceCount < NP_MAX_LIST) {
        const char *end = strchr(start, ',');
        size_t length = end ? (size_t)(end - start) : strlen(start);
        char item[NP_LIST_TEXT];
        size_t copy = min(length, sizeof(item) - 1);
        memcpy(item, start, copy);
        item[copy] = '\0';
        String trimmed(item);
        trimmed.trim();
        if (trimmed.length()) npCopyText(trimmed.c_str(), s.sources[s.sourceCount++], NP_LIST_TEXT);
        if (!end) break;
        start = end + 1;
      }
      break;
    }
  }
}

static void npRehashLists(NpEntityState &s) {
  uint32_t hash = 2166136261UL;
  for (uint8_t i = 0; i < s.sourceCount; i++) hash = npFnv(hash, s.sources[i]);
  hash = npFnv(hash, "|");
  for (uint8_t i = 0; i < s.soundModeCount; i++) hash = npFnv(hash, s.soundModes[i]);
  s.listHash = hash;
}

/* A dotted path ("player.volume") inside a JSON payload. */
static JsonVariantConst npJsonPath(JsonVariantConst root, const char *path) {
  JsonVariantConst at = root;
  char key[48];
  const char *c = path;
  while (*c) {
    size_t n = 0;
    while (*c && *c != '.' && n < sizeof(key) - 1) key[n++] = *c++;
    key[n] = '\0';
    if (*c == '.') c++;
    at = at[key];
    if (at.isNull()) return at;
  }
  return at;
}

static void npApplyJsonPayload(NpEntityState &s, const NpSourceSettings &half,
                               const char *payload, size_t length) {
  JsonDocument doc(&psramJsonAllocator);
  if (deserializeJson(doc, payload, length)) {
    Serial.println("Now Playing: MQTT state topic is not JSON");
    return;
  }
  s.valid = true;
  if (!s.state[0]) strlcpy(s.state, "on", sizeof(s.state));
  for (uint8_t f = 0; f < NPF_COUNT; f++) {
    if (!half.mqttFields[f][0]) continue;
    JsonVariantConst value = npJsonPath(doc.as<JsonVariantConst>(), half.mqttFields[f]);
    if (value.isNull()) continue;
    if (f == NPF_SOURCES && value.is<JsonArrayConst>()) {
      s.sourceCount = 0;
      for (JsonVariantConst item : value.as<JsonArrayConst>()) {
        if (s.sourceCount >= NP_MAX_LIST) break;
        npCopyText(item | "", s.sources[s.sourceCount++], NP_LIST_TEXT);
      }
      continue;
    }
    String text;
    if (value.is<const char *>()) text = value.as<const char *>();
    else if (value.is<bool>()) text = value.as<bool>() ? "true" : "false";
    else if (value.is<float>()) text = String(value.as<float>(), 3);
    else serializeJson(value, text);
    npApplyField(s, half, f, text.c_str());
  }
  npRehashLists(s);
  npDirty = true;
}

static void npApplyMqttMessage(NpEntityState &s, const NpSourceSettings &half,
                               const char *topic, const char *payload, size_t length) {
  if (half.type != NP_SRC_MQTT || !topic) return;
  if (half.mqttJsonTopic[0]) {
    if (strcmp(topic, half.mqttJsonTopic) == 0) npApplyJsonPayload(s, half, payload, length);
    return;
  }
  for (uint8_t f = 0; f < NPF_COUNT; f++) {
    if (!half.mqttFields[f][0] || strcmp(topic, half.mqttFields[f]) != 0) continue;
    char value[200];
    size_t copy = min(length, sizeof(value) - 1);
    memcpy(value, payload, copy);
    value[copy] = '\0';
    s.valid = true;
    if (!s.state[0]) strlcpy(s.state, "on", sizeof(s.state));
    npApplyField(s, half, f, value);
    if (f == NPF_SOURCES) npRehashLists(s);
    npDirty = true;
  }
}

/*
  Every MQTT message the remote's own client receives, before the tiles'
  48-character copy - so a JSON state topic arrives whole. Called from
  mqttMessageArrived(), on the loop.
*/
static void npPickShown();

void nowPlayingMqttMessage(const char *topic, const uint8_t *payload, unsigned int length) {
  if (!npStorageReady()) return;
  uint8_t keep = npCurIndex;
  for (uint8_t i = 0; i < npSetupCount; i++) {
    npUse(i);
    for (uint8_t m = 0; m < npCur->mediaCount; m++) {
      npApplyMqttMessage(npRt->media[m], npCur->media[m], topic, (const char *)payload, length);
    }
    npApplyMqttMessage(npVolume, npSettings.volume, topic, (const char *)payload, length);
    npPickShown();
  }
  npUse(keep);
}

static bool npTopicListed(const char *topics[], uint8_t count, const char *topic) {
  for (uint8_t i = 0; i < count; i++) if (strcmp(topics[i], topic) == 0) return true;
  return false;
}

static void npAddTopics(const NpSourceSettings &half, const char *topics[], uint8_t &count,
                        uint8_t maximum) {
  if (half.type != NP_SRC_MQTT) return;
  if (half.mqttJsonTopic[0]) {
    if (count < maximum && !npTopicListed(topics, count, half.mqttJsonTopic)) {
      topics[count++] = half.mqttJsonTopic;
    }
    return;
  }
  for (uint8_t f = 0; f < NPF_COUNT && count < maximum; f++) {
    if (half.mqttFields[f][0] && !npTopicListed(topics, count, half.mqttFields[f])) {
      topics[count++] = half.mqttFields[f];
    }
  }
}

/* Topics the MQTT subscriptions should include, for every named widget. */
uint8_t nowPlayingMqttTopics(const char *topics[], uint8_t maximum) {
  uint8_t count = 0;
  if (!npStorageReady()) return 0;
  for (uint8_t i = 0; i < npSetupCount; i++) {
    for (uint8_t m = 0; m < npSetups[i].mediaCount; m++) npAddTopics(npSetups[i].media[m], topics, count, maximum);
    npAddTopics(npSetups[i].volume, topics, count, maximum);
  }
  return count;
}

/*
  With a dock carrying MQTT, per-field values come back through the tiles'
  live-state table (up to 47 characters each). Picked up from there.
*/
static void npMqttFromLiveStates(NpEntityState &s, const NpSourceSettings &half,
                                 char seen[][48]) {
  if (half.type != NP_SRC_MQTT || half.mqttJsonTopic[0]) return;
  for (uint8_t f = 0; f < NPF_COUNT; f++) {
    if (!half.mqttFields[f][0]) continue;
    const char *value = liveStateFor(half.mqttFields[f]);
    if (!value || strcmp(value, seen[f]) == 0) continue;
    strlcpy(seen[f], value, 48);
    npApplyMqttMessage(s, half, half.mqttFields[f], value, strlen(value));
  }
}

/* Homebridge: one service through the UI's REST API. HomeKit has no titles or
   artwork, so this is power, play state, input, mute and volume. */
static bool npHomebridgeInputNames(NpEntityState &s, int aid) {
  String response, error;
  int status = 0;
  if (!homebridgeAuthorizedRequest("GET", "/api/accessories", "", response, status, error)) {
    Serial.printf("Now Playing: Homebridge inputs - %s\n", error.c_str());
    return false;
  }
  JsonDocument filter;
  JsonObject item = filter[0].to<JsonObject>();
  item["aid"] = true;
  item["type"] = true;
  item["values"]["Identifier"] = true;
  item["values"]["ConfiguredName"] = true;
  item["values"]["IsConfigured"] = true;
  item["values"]["CurrentVisibilityState"] = true;
  JsonDocument doc(&psramJsonAllocator);
  if (deserializeJson(doc, response, DeserializationOption::Filter(filter))) return false;
  s.sourceCount = 0;
  for (JsonObjectConst service : doc.as<JsonArrayConst>()) {
    if ((service["aid"] | -1) != aid || strcmp(service["type"] | "", "InputSource") != 0) continue;
    JsonObjectConst values = service["values"].as<JsonObjectConst>();
    if ((values["IsConfigured"] | 1) == 0 || (values["CurrentVisibilityState"] | 0) != 0) continue;
    if (s.sourceCount >= NP_MAX_LIST) break;
    npCopyText(values["ConfiguredName"] | "Input", s.sources[s.sourceCount], NP_LIST_TEXT);
    s.sourceIds[s.sourceCount] = values["Identifier"] | 0;
    s.sourceCount++;
  }
  npRehashLists(s);
  return true;
}

bool npReadHomebridge(NpEntityState &s, const NpSourceSettings &half) {
  String response, error;
  int status = 0;
  String path = String("/api/accessories/") + half.accessory;
  if (!homebridgeAuthorizedRequest("GET", path, "", response, status, error)) {
    Serial.printf("Now Playing: Homebridge %s - %s\n", half.accessory, error.c_str());
    if (status == 404) { s.valid = false; npDirty = true; }
    return false;
  }
  JsonDocument filter;
  filter["aid"] = true;
  filter["serviceName"] = true;
  filter["values"] = true;
  JsonDocument doc(&psramJsonAllocator);
  if (deserializeJson(doc, response, DeserializationOption::Filter(filter))) return false;
  JsonObjectConst values = doc["values"].as<JsonObjectConst>();
  int aid = doc["aid"] | -1;

  NpEntityState &next = npScratch;
  next = s;   // keeps the input names between reads
  next.valid = true;
  next.title[0] = next.subtitle[0] = next.app[0] = '\0';
  npCopyText(values["ConfiguredName"] | (doc["serviceName"] | half.accessory),
             next.friendly, sizeof(next.friendly));
  bool on = true;
  next.hbPower = 0;
  if (!values["Active"].isNull()) { on = (values["Active"] | 0) != 0; next.hbPower = 1; }
  else if (!values["On"].isNull()) { on = values["On"] | false; next.hbPower = 2; }
  int media = values["CurrentMediaState"] | -1;
  next.hasPlayState = media >= 0;
  const char *state = !on ? "off" : media == 0 ? "playing" : media == 1 ? "paused"
                    : media == 2 ? "idle" : "on";
  strlcpy(next.state, state, sizeof(next.state));
  next.hasVolume = !values["Volume"].isNull();
  if (next.hasVolume) next.volume = constrain((float)(values["Volume"] | 0) / 100.0f, 0.0f, 1.0f);
  next.muted = values["Mute"] | false;
  next.hasPosition = false;

  if (!values["ActiveIdentifier"].isNull()) {
    if (!next.hbInputsLoaded) next.hbInputsLoaded = npHomebridgeInputNames(next, aid);
    int32_t active = values["ActiveIdentifier"] | -1;
    next.source[0] = '\0';
    for (uint8_t i = 0; i < next.sourceCount; i++) {
      if (next.sourceIds[i] == active) strlcpy(next.source, next.sources[i], sizeof(next.source));
    }
  }
  bool changed = memcmp(&s, &next, sizeof(next)) != 0;
  s = next;
  if (changed) npDirty = true;
  return true;
}

/* Chromecast: what the dock reports for the Media widget, as this half. */
static void npFromChromecast(NpEntityState &s, const NpSourceSettings &half) {
  NpEntityState &next = npScratch;
  memset(&next, 0, sizeof(next));
  next.valid = true;
  strlcpy(next.friendly, half.name[0] ? half.name : "Chromecast", sizeof(next.friendly));
  strlcpy(next.state, !nowPlaying.valid ? "idle" : nowPlaying.playing ? "playing" : "paused",
          sizeof(next.state));
  next.hasPlayState = nowPlaying.valid;
  if (nowPlaying.valid) {
    strlcpy(next.title, nowPlaying.title, sizeof(next.title));
    strlcpy(next.subtitle, nowPlaying.subtitle, sizeof(next.subtitle));
    strlcpy(next.app, nowPlaying.source, sizeof(next.app));
    next.hasPosition = nowPlaying.duration > 0;
    next.position = nowPlaying.position;
    next.duration = nowPlaying.duration;
    next.positionAtMs = nowPlaying.positionAtMs;
  }
  if (memcmp(&s, &next, sizeof(next)) != 0) {
    s = next;
    npDirty = true;
  }
}

/* The keys device, by id. */
static Device *npFindDevice(const char *id) {
  if (!id || !id[0]) return nullptr;
  for (uint8_t d = 0; d < DEVICE_COUNT; d++) {
    if (strcmp(devices[d].id, id) == 0) return &devices[d];
  }
  return nullptr;
}

static DeviceCommand *npFindCommand(Device *device, const char *id) {
  if (!device || !id || !id[0]) return nullptr;
  for (uint16_t c = 0; c < device->commandCount; c++) {
    if (strcmp(device->commands[c].id, id) == 0) return &device->commands[c];
  }
  return nullptr;
}

/* None: nothing reports back, so show only what the remote itself knows -
   the device's tracked power and the last input picked here. */

static void npFromNothing(NpEntityState &s, const NpSourceSettings &half, uint8_t slot) {
  NpEntityState &next = npScratch;
  memset(&next, 0, sizeof(next));
  Device *device = npFindDevice(half.keysDevice);
  next.valid = true;
  next.guessed = true;
  strlcpy(next.friendly, half.name[0] ? half.name : device ? device->name : "Receiver",
          sizeof(next.friendly));
  bool on = true;
  if (device && device->powerTrackingEnabled) on = rememberedDeviceOn(*device);
  strlcpy(next.state, on ? "on" : "off", sizeof(next.state));
  strlcpy(next.source, npRt->guessedInput[slot ? 1 : 0], sizeof(next.source));
  if (memcmp(&s, &next, sizeof(next)) != 0) {
    s = next;
    npDirty = true;
  }
}

/* ------------------------------------------------------------- artwork *
   The player's entity_picture - a poster on an Apple TV, the app's icon on
   a Roku - fetched through Home Assistant, fitted into 96x96 and cached on
   the SD card in the same raw RGB565 form as the Media widget's posters.
   The cache key leaves out Home Assistant's rotating access token, so the
   same picture is found again tomorrow.
 * ---------------------------------------------------------------------- */
static void npArtKeyFor(const char *picture, char *out, size_t size) {
  out[0] = '\0';
  if (!picture || !picture[0]) return;
  String key(picture);
  int at = key.indexOf("token=");
  if (at >= 0) {
    int end = key.indexOf('&', at);
    key.remove(at, end < 0 ? key.length() - at : end - at + 1);
  }
  strlcpy(out, key.c_str(), size);
}

void npArtRelease() {
  if (npArtPixels) { free(npArtPixels); npArtPixels = nullptr; }
  npArtDescriptor = lv_img_dsc_t{};
  npArtKey[0] = '\0';
}

const void *npArtSource() {
  return npArtPixels ? (const void *)&npArtDescriptor : nullptr;
}

static bool npArtAdopt(uint8_t *pixels, uint16_t width, uint16_t height, const char *key) {
  npArtRelease();
  npArtPixels = pixels;
  npArtDescriptor.header.always_zero = 0;
  npArtDescriptor.header.w = width;
  npArtDescriptor.header.h = height;
  npArtDescriptor.header.cf = LV_IMG_CF_TRUE_COLOR;
  npArtDescriptor.data_size = (uint32_t)width * height * 2;
  npArtDescriptor.data = npArtPixels;
  strlcpy(npArtKey, key, sizeof(npArtKey));
  npDirty = true;
  return true;
}

static bool npArtLoadFromCard(const char *path, const char *key) {
  if (!sdReady || !SD.exists(path)) return false;
  File file = SD.open(path, FILE_READ);
  if (!file) return false;
  uint16_t width = 0, height = 0;
  if (file.read((uint8_t *)&width, 2) != 2 || file.read((uint8_t *)&height, 2) != 2 ||
      !width || !height || width > 256 || height > 256) {
    file.close();
    return false;
  }
  size_t bytes = (size_t)width * height * 2;
  uint8_t *pixels = (uint8_t *)(psramFound() ? ps_malloc(bytes) : malloc(bytes));
  if (!pixels) { file.close(); return false; }
  size_t got = file.read(pixels, bytes);
  file.close();
  if (got != bytes) { free(pixels); return false; }
  return npArtAdopt(pixels, width, height, key);
}

/* Downloads, decodes and caches one picture. Blocking, like every other
   network read here, and only ever run with the widget on screen. */
static bool npArtDownload(const char *picture, const char *key, const char *path) {
  if (WiFi.status() != WL_CONNECTED) return false;   // never wait for Wi-Fi on the loop
  if (!haBaseUrl.length() && strncmp(picture, "http", 4) != 0) return false;
  String url = picture;
  String base = normaliseHomeAssistantUrl(haBaseUrl);
  if (!url.startsWith("http://") && !url.startsWith("https://")) url = base + url;
  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(8000);
  if (!http.begin(url)) return false;
  // The token goes to Home Assistant only, never to an outside image host.
  if (url.startsWith(base + "/")) http.addHeader("Authorization", "Bearer " + haToken);
  int status = http.GET();
  if (status != 200) {
    Serial.printf("Now Playing: artwork HTTP %d\n", status);
    http.end();
    return false;
  }
  const size_t limit = 400UL * 1024UL;
  int declared = http.getSize();
  if (declared > (int)limit) {
    Serial.printf("Now Playing: artwork too large (%d bytes)\n", declared);
    http.end();
    return false;
  }
  size_t capacity = declared > 0 ? (size_t)declared : limit;
  uint8_t *data = (uint8_t *)(psramFound() ? ps_malloc(capacity) : malloc(capacity));
  if (!data) { http.end(); return false; }
  auto *stream = http.getStreamPtr();
  size_t length = 0;
  uint32_t started = millis();
  while (http.connected() && length < capacity && millis() - started < 8000UL) {
    size_t available = stream->available();
    if (!available) {
      if (declared > 0 && length >= (size_t)declared) break;
      delay(2);
      continue;
    }
    int got = stream->readBytes(data + length, min(available, capacity - length));
    if (got <= 0) break;
    length += (size_t)got;
    if (declared > 0 && length >= (size_t)declared) break;
  }
  http.end();
  if (length < 16) { free(data); return false; }

  lgfx::LGFX_Sprite sprite;
  sprite.setColorDepth(16);
  sprite.setPsram(true);
  if (!sprite.createSprite(NP_ART_SIZE, NP_ART_SIZE)) { free(data); return false; }
  sprite.fillScreen(sprite.color565(28, 38, 51));
  bool png = data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G';
  bool jpeg = data[0] == 0xFF && data[1] == 0xD8;
  // A scale of zero fits the picture inside the box, centred.
  bool drawn = png
    ? sprite.drawPng(data, length, 0, 0, NP_ART_SIZE, NP_ART_SIZE, 0, 0, 0.0f, 0.0f,
                     lgfx::datum_t::middle_center)
    : jpeg
    ? sprite.drawJpg(data, length, 0, 0, NP_ART_SIZE, NP_ART_SIZE, 0, 0, 0.0f, 0.0f,
                     lgfx::datum_t::middle_center)
    : false;
  free(data);
  if (!drawn) {
    Serial.println("Now Playing: artwork is not a JPEG or PNG the remote can decode");
    sprite.deleteSprite();
    return false;
  }

  const size_t bytes = (size_t)NP_ART_SIZE * NP_ART_SIZE * 2;
  uint8_t *pixels = (uint8_t *)(psramFound() ? ps_malloc(bytes) : malloc(bytes));
  if (!pixels) { sprite.deleteSprite(); return false; }
  // The sprite holds byte-swapped RGB565; LVGL here wants it native.
  const uint16_t *source = (const uint16_t *)sprite.getBuffer();
  uint16_t *target = (uint16_t *)pixels;
  for (size_t i = 0; i < (size_t)NP_ART_SIZE * NP_ART_SIZE; i++) {
    uint16_t v = source[i];
    target[i] = (uint16_t)((v >> 8) | (v << 8));
  }
  sprite.deleteSprite();

  if (sdReady) {
    if (!SD.exists(MEDIA_ART_DIR)) SD.mkdir(MEDIA_ART_DIR);
    String temporary = String(path) + ".tmp";
    File file = SD.open(temporary.c_str(), FILE_WRITE);
    if (file) {
      uint16_t size = NP_ART_SIZE;
      bool ok = file.write((const uint8_t *)&size, 2) == 2 &&
                file.write((const uint8_t *)&size, 2) == 2 &&
                file.write(pixels, bytes) == bytes;
      file.close();
      if (ok) {
        if (SD.exists(path)) SD.remove(path);
        SD.rename(temporary.c_str(), path);
      } else {
        SD.remove(temporary.c_str());
      }
    }
  }
  Serial.printf("Now Playing: artwork cached (%u bytes source)\n", (unsigned)length);
  return npArtAdopt(pixels, NP_ART_SIZE, NP_ART_SIZE, key);
}

bool nowPlayingOnScreen();

/* The picture the media half shows: the Media widget's poster for a
   Chromecast, otherwise this widget's own. */
const void *npMediaArtSource() {
  if (npCurMedia.type == NP_SRC_CAST) return mediaArtSource();
  return npArtSource();
}

bool nowPlayingSetupOnScreen(uint8_t index);

/* Artwork for the current setup's shown source. */
static void npServiceArtworkFor(uint32_t now) {
  uint8_t type = npCurMedia.type;
  if (!npSettings.artwork || (type != NP_SRC_HA && type != NP_SRC_MQTT)) {
    if (npArtPixels) npArtRelease();
    return;
  }
  char key[200];
  npArtKeyFor(npMedia.valid && !npIsOff(npMedia) ? npMedia.picture : "", key, sizeof(key));
  if (!key[0]) {
    if (npArtPixels) npArtRelease();
    return;
  }
  if (strcmp(key, npArtKey) == 0) return;
  if (displaySleeping || !nowPlayingSetupOnScreen(npCurIndex)) return;

  char path[64];
  mediaArtFileForUrl(key, path, sizeof(path));
  if (npArtLoadFromCard(path, key)) return;

  if (strcmp(key, npArtFailedKey) == 0) {
    if (npArtFailures >= 3) return;
    if (npArtRetryAtMs && (int32_t)(now - npArtRetryAtMs) < 0) return;
  } else {
    strlcpy(npArtFailedKey, key, sizeof(npArtFailedKey));
    npArtFailures = 0;
  }
  if (WiFi.status() != WL_CONNECTED) return;   // the poll brings the radio up
  // Shown without artwork meanwhile, rather than with the previous title's.
  if (npArtPixels) npArtRelease();
  if (!npArtDownload(npMedia.picture, key, path)) {
    npArtFailures++;
    npArtRetryAtMs = now + 15000UL;
  }
}

void serviceNowPlayingArtwork(uint32_t now) {
  uint8_t keep = npCurIndex;
  for (uint8_t i = 0; i < npSetupCount; i++) {
    npUse(i);
    if (nowPlayingSetupOnScreen(i)) npServiceArtworkFor(now);
    else if (!npSettings.artwork && npArtPixels) npArtRelease();
  }
  npUse(keep);
}

/* ------------------------------------------------------------- polling */

bool nowPlayingPopupActive() {
  return npPopup != nullptr;
}

static bool npPolled(const NpSourceSettings &half) {
  if (half.type == NP_SRC_HA) return half.entity[0] && homeAssistantConfigured();
  if (half.type == NP_SRC_HOMEBRIDGE) {
    return half.accessory[0] && homebridgeAddress.length() && homebridgeUsername.length();
  }
  return false;
}

/* Two halves that are the same thing - the same device, entity or
   accessory - so one read serves both, and the audio section need not name
   it again. */
static bool npSameEntry(const NpSourceSettings &a, const NpSourceSettings &b) {
  if (a.device[0] && b.device[0]) return strcmp(a.device, b.device) == 0;
  if (a.type != b.type) return false;
  if (a.type == NP_SRC_HA) return a.entity[0] && strcmp(a.entity, b.entity) == 0;
  if (a.type == NP_SRC_HOMEBRIDGE) return a.accessory[0] && strcmp(a.accessory, b.accessory) == 0;
  return false;
}

bool nowPlayingSetupOnScreen(uint8_t index);

/* Whether setup `index` needs its state kept fresh right now. */
static bool npSetupWanted(uint8_t index) {
  if (index >= npSetupCount || displaySleeping) return false;
  const NpRuntime &rt = npRuntimes[index];
  return nowPlayingSetupOnScreen(index) ||
         (nowPlayingPopupActive() && npPopupSetupIndex == index) ||
         rt.refreshMediaAtMs || rt.refreshVolumeAtMs || rt.refreshVolumeLateMs;
}

static bool npSetupPolled(uint8_t index) {
  const NpSetup &setup = npSetups[index];
  for (uint8_t m = 0; m < setup.mediaCount; m++) if (npPolled(setup.media[m])) return true;
  return npPolled(setup.volume);
}

/* Whether anything on screen needs a fresh read over the network. */
bool nowPlayingPollWanted() {
  if (displaySleeping || !npStorageReady()) return false;
  for (uint8_t i = 0; i < npSetupCount; i++) {
    if (npSetupPolled(i) && npSetupWanted(i)) return true;
  }
  return false;
}

static bool npDue(uint32_t &at, uint32_t now) {
  if (!at || (int32_t)(now - at) < 0) return false;
  at = 0;
  return true;
}

static bool npRead(NpEntityState &s, const NpSourceSettings &half) {
  if (!npPolled(half)) return false;
  if (half.type == NP_SRC_HA) return npReadHa(s, half.entity);
  return npReadHomebridge(s, half);
}

/*
  Several "Now playing from" sources: show whichever is playing (the first in
  the list if more than one is), else the last one seen playing, else the
  first. Kept per setup.
*/
static void npPickShown() {
  uint8_t count = max((uint8_t)1, npCur->mediaCount);
  uint8_t shown = npRt->shown < count ? npRt->shown : 0;
  int8_t playing = -1;
  for (uint8_t m = 0; m < npCur->mediaCount; m++) {
    if (npIsPlaying(npRt->media[m])) { playing = (int8_t)m; break; }
  }
  if (playing >= 0) {
    shown = (uint8_t)playing;
    npRt->lastPlayed = shown;
  } else if (npRt->lastPlayed < count) {
    shown = npRt->lastPlayed;
  }
  if (shown != npRt->shown) {
    npRt->shown = shown;
    npDirty = true;
  }
}

/* Reads one media source, and the audio half too if it is the same entry. */
static void npReadMedia(uint8_t m) {
  if (m >= npCur->mediaCount) return;
  if (!npRead(npRt->media[m], npCur->media[m])) return;
  if (npSameEntry(npCur->media[m], npCur->volume)) npRt->volume = npRt->media[m];
}

/* Reads the audio half, and any media source that is the same entry. */
static void npReadVolume() {
  if (!npRead(npRt->volume, npCur->volume)) return;
  for (uint8_t m = 0; m < npCur->mediaCount; m++) {
    if (npSameEntry(npCur->media[m], npCur->volume)) npRt->media[m] = npRt->volume;
  }
}

/* One read for the current setup, if one is due. */
static void npPollSetup(uint32_t now) {
  // One background read at a time; what is due waits for it rather than
  // being dropped (a read-back after a key press, say).
  if (npFetchBusy()) return;
  bool pollShown = npRt->shown < npCur->mediaCount && npPolled(npCurMedia);
  bool pollVolume = npPolled(npCur->volume);
  bool volumeIsShown = pollShown && npSameEntry(npCurMedia, npCur->volume);
  if (pollVolume && (npDue(npRefreshVolumeAtMs, now) || npDue(npRefreshVolumeLateMs, now))) {
    npReadVolume();
  } else if (pollShown && npDue(npRefreshMediaAtMs, now)) {
    npReadMedia(npRt->shown);
  } else if (!npPollNextMs || (int32_t)(now - npPollNextMs) >= 0) {
    // In turn: the source on screen, the audio, the source on screen, the
    // audio, then one of the others - so a second source starting to play
    // is noticed within a few rounds.
    uint8_t turn = npPollTurn++ % 5;
    bool others = false;
    for (uint8_t m = 0; m < npCur->mediaCount; m++) {
      if (m != npRt->shown && npPolled(npCur->media[m])) others = true;
    }
    if (turn == 4 && others) {
      for (uint8_t step = 0; step < npCur->mediaCount; step++) {
        uint8_t m = (uint8_t)((npRt->pollOther + 1 + step) % npCur->mediaCount);
        if (m == npRt->shown || !npPolled(npCur->media[m])) continue;
        npRt->pollOther = m;
        npReadMedia(m);
        break;
      }
    } else if ((turn % 2 == 0 || !pollVolume || volumeIsShown) && pollShown) {
      npReadMedia(npRt->shown);
    } else if (pollVolume) {
      npReadVolume();
    }
    npPollNextMs = now + ((pollShown && pollVolume && !volumeIsShown) ? 2000UL : 2500UL);
  }
  npPickShown();
}

/* One round of reads across the named widgets that need them. The caller has
   the station connected. */
void pollNowPlaying(uint32_t now) {
  if (!npStorageReady()) return;
  uint8_t keep = npCurIndex;
  for (uint8_t i = 0; i < npSetupCount; i++) {
    if (!npSetupPolled(i) || !npSetupWanted(i)) continue;
    npUse(i);
    npPollSetup(now);
  }
  npUse(keep);
}

/* Sources that arrive rather than being fetched, for the current setup. */
static void npServiceLocalSourcesFor() {
  for (uint8_t m = 0; m < npCur->mediaCount; m++) {
    const NpSourceSettings &half = npCur->media[m];
    NpEntityState &state = npRt->media[m];
    if (half.type == NP_SRC_CAST) npFromChromecast(state, half);
    else if (half.type == NP_SRC_MQTT) npMqttFromLiveStates(state, half, npRt->mqttSeen[m]);
    else if (half.type == NP_SRC_NONE && half.keysDevice[0]) npFromNothing(state, half, 0);
  }
  const NpSourceSettings &audio = npCur->volume;
  if (audio.type == NP_SRC_MQTT) npMqttFromLiveStates(npRt->volume, audio, npRt->mqttSeen[NP_MAX_MEDIA]);
  else if (audio.type == NP_SRC_NONE && audio.keysDevice[0]) npFromNothing(npRt->volume, audio, 1);
  npPickShown();
}

static void npServiceLocalSources(uint32_t now) {
  static uint32_t lastMs = 0;
  if (now - lastMs < 400UL) return;
  lastMs = now;
  uint8_t keep = npCurIndex;
  for (uint8_t i = 0; i < npSetupCount; i++) {
    if (!npSetupWanted(i)) continue;
    npUse(i);
    npServiceLocalSourcesFor();
  }
  npUse(keep);
}

/* The Chromecast device a named widget on screen reads, if any. */
const char *nowPlayingCastDevice() {
  if (displaySleeping || !npStorageReady()) return nullptr;
  for (uint8_t i = 0; i < npSetupCount; i++) {
    if (!nowPlayingSetupOnScreen(i)) continue;
    for (uint8_t m = 0; m < npSetups[i].mediaCount; m++) {
      const NpSourceSettings &half = npSetups[i].media[m];
      if (half.type == NP_SRC_CAST) return half.keysDevice;
    }
  }
  return nullptr;
}

/* Whether the Media widget's Chromecast feed should run for a Now Playing widget. */
bool nowPlayingWantsCast() {
  return nowPlayingCastDevice() != nullptr;
}

/* After a command, read back soon - and again a moment later, because a
   receiver often reports the new level only after it has finished ramping. */
void npRequestRefresh(bool media, bool volume) {
  uint32_t now = millis();
  if (media) npRefreshMediaAtMs = now + 350UL;
  if (volume) {
    npRefreshVolumeAtMs = now + 300UL;
    npRefreshVolumeLateMs = now + 1400UL;
  }
}

/* ------------------------------------------------------------ commands */

static bool npCall(const char *entity, const char *service, const char *key = nullptr,
                   uint8_t kind = HA_DATA_NONE, const char *text = nullptr,
                   float value = 0.0f) {
  if (!entity || !entity[0]) return false;
  DeviceCommand command;
  memset(&command, 0, sizeof(command));
  command.kind = DeviceCommand::HOMEASSISTANT;
  command.haEntityId = const_cast<char *>(entity);
  command.haService = const_cast<char *>(service);
  command.haDataKey = const_cast<char *>(key ? key : "");
  command.haDataKind = kind;
  command.haDataText = const_cast<char *>(text ? text : "");
  command.haDataValue = value;
  command.haHasData = kind == HA_DATA_NUMBER;
  command.haShowState = false;
  return transmitIrCommand(command);
}

/* A Homebridge characteristic write: operation 0 sets, 1 toggles. */
static bool npHomebridgeWrite(const char *accessory, const char *characteristic, float value,
                              uint8_t valueType = 2, uint8_t operation = 0) {
  if (!accessory || !accessory[0]) return false;
  DeviceCommand command;
  memset(&command, 0, sizeof(command));
  command.kind = DeviceCommand::HOMEBRIDGE;
  strlcpy(command.homebridgeAccessoryId, accessory, sizeof(command.homebridgeAccessoryId));
  strlcpy(command.homebridgeCharacteristic, characteristic, sizeof(command.homebridgeCharacteristic));
  command.homebridgeValue = value;
  command.homebridgeValueType = valueType;
  command.homebridgeOperation = operation;
  return transmitIrCommand(command);
}

/* A key through the half's chosen device, when one is mapped. */
static bool npMappedKey(const NpSourceSettings &half, uint8_t key, bool &handled) {
  handled = false;
  if (!half.keysDevice[0] || key >= NPK_COUNT || !half.keys[key][0]) return false;
  DeviceCommand *command = npFindCommand(npFindDevice(half.keysDevice), half.keys[key]);
  if (!command) {
    Serial.printf("Now Playing: key %s is mapped to a missing command\n", NP_KEY_NAMES[key]);
    return false;
  }
  handled = true;
  return transmitRuntimeCommand(command) != RUNTIME_COMMAND_FAILED;
}

/* HomeKit RemoteKey values. */
static const int NP_HK_NEXT = 2, NP_HK_PREVIOUS = 3, NP_HK_PLAY_PAUSE = 11;

/*
  Sends one key for a half: its mapped device command if there is one,
  otherwise what its source can do itself. Returns whether anything went.
*/
static bool npSendKey(const NpSourceSettings &half, NpEntityState &s, uint8_t key) {
  bool handled = false;
  bool sent = npMappedKey(half, key, handled);
  if (handled) return sent;
  if (half.type == NP_SRC_HA) {
    const char *entity = half.entity;
    switch (key) {
      case NPK_VOLUME_UP: return npCall(entity, "media_player.volume_up");
      case NPK_VOLUME_DOWN: return npCall(entity, "media_player.volume_down");
      case NPK_MUTE: return npCall(entity, "media_player.volume_mute", "is_volume_muted",
                                   s.muted ? HA_DATA_FALSE : HA_DATA_TRUE);
      case NPK_POWER_ON: return npCall(entity, "media_player.turn_on");
      case NPK_POWER_OFF: return npCall(entity, "media_player.turn_off");
      case NPK_PLAY_PAUSE: return npCall(entity, "media_player.media_play_pause");
      case NPK_NEXT: return npCall(entity, "media_player.media_next_track");
      case NPK_PREVIOUS: return npCall(entity, "media_player.media_previous_track");
    }
  } else if (half.type == NP_SRC_HOMEBRIDGE) {
    const char *accessory = half.accessory;
    switch (key) {
      case NPK_VOLUME_UP: return npHomebridgeWrite(accessory, "VolumeSelector", 0);
      case NPK_VOLUME_DOWN: return npHomebridgeWrite(accessory, "VolumeSelector", 1);
      case NPK_MUTE: return npHomebridgeWrite(accessory, "Mute", s.muted ? 0 : 1, 1);
      case NPK_POWER_ON:
        return s.hbPower == 2 ? npHomebridgeWrite(accessory, "On", 1, 1)
                              : npHomebridgeWrite(accessory, "Active", 1);
      case NPK_POWER_OFF:
        return s.hbPower == 2 ? npHomebridgeWrite(accessory, "On", 0, 1)
                              : npHomebridgeWrite(accessory, "Active", 0);
      case NPK_PLAY_PAUSE: return npHomebridgeWrite(accessory, "RemoteKey", NP_HK_PLAY_PAUSE);
      case NPK_NEXT: return npHomebridgeWrite(accessory, "RemoteKey", NP_HK_NEXT);
      case NPK_PREVIOUS: return npHomebridgeWrite(accessory, "RemoteKey", NP_HK_PREVIOUS);
    }
  }
  Serial.printf("Now Playing: no command for %s - map one in WebConfig\n", NP_KEY_NAMES[key]);
  return false;
}

static bool npHasKey(const NpSourceSettings &half, uint8_t key) {
  if (half.keysDevice[0] && half.keys[key][0]) return true;
  return half.type == NP_SRC_HA || half.type == NP_SRC_HOMEBRIDGE;
}

/* The input grid: the mapped device's input commands when there are any,
   otherwise the source's own list. */
static uint8_t npInputCount() {
  const NpSourceSettings &half = npSettings.volume;
  if (half.keysDevice[0] && half.inputCount) return half.inputCount;
  return npVolume.sourceCount;
}

static const char *npInputLabel(uint8_t index) {
  const NpSourceSettings &half = npSettings.volume;
  if (half.keysDevice[0] && half.inputCount) {
    DeviceCommand *command = npFindCommand(npFindDevice(half.keysDevice), half.inputs[index]);
    return command ? command->label : "?";
  }
  return index < npVolume.sourceCount ? npVolume.sources[index] : "";
}

static bool npSelectInput(uint8_t index) {
  const NpSourceSettings &half = npSettings.volume;
  if (index >= npInputCount()) return false;
  const char *label = npInputLabel(index);
  bool sent = false;
  if (half.keysDevice[0] && half.inputCount) {
    DeviceCommand *command = npFindCommand(npFindDevice(half.keysDevice), half.inputs[index]);
    sent = command && transmitRuntimeCommand(command) != RUNTIME_COMMAND_FAILED;
  } else if (half.type == NP_SRC_HA) {
    sent = npCall(half.entity, "media_player.select_source", "source", HA_DATA_TEXT, label);
  } else if (half.type == NP_SRC_HOMEBRIDGE) {
    sent = npHomebridgeWrite(half.accessory, "ActiveIdentifier", (float)npVolume.sourceIds[index]);
  }
  if (sent) {
    strlcpy(npVolume.source, label, sizeof(npVolume.source));
    strlcpy(npRt->guessedInput[1], label, sizeof(npRt->guessedInput[1]));
    npDirty = true;
  }
  return sent;
}

void npShowVolumePopup(const char *action);
void npShowReceiverPanel(bool show);

void runNowPlayingAction(uint8_t action, uint8_t index) {
  const NpSourceSettings &media = npCurMedia;
  const NpSourceSettings &volume = npSettings.volume;
  switch (action) {
    case NP_ACT_PLAY_PAUSE:
      if (npSendKey(media, npMedia, NPK_PLAY_PAUSE)) {
        // Shown at once; the read-back confirms it.
        if (npIsPlaying(npMedia)) {
          npMedia.position = npMediaPosition();
          npMedia.positionAtMs = millis();
          strlcpy(npMedia.state, "paused", sizeof(npMedia.state));
        } else if (npStateIs(npMedia, "paused")) {
          npMedia.positionAtMs = millis();
          strlcpy(npMedia.state, "playing", sizeof(npMedia.state));
        }
        npDirty = true;
        npRequestRefresh(true, false);
      }
      break;
    case NP_ACT_BACK:
    case NP_ACT_FORWARD: {
      bool forward = action == NP_ACT_FORWARD;
      bool ok;
      bool mapped = media.keysDevice[0] && media.keys[forward ? NPK_NEXT : NPK_PREVIOUS][0];
      if (!mapped && media.type == NP_SRC_HA && (npMedia.supported & NP_FEATURE_SEEK) &&
          npMedia.hasPosition) {
        int32_t target = (int32_t)npMediaPosition() + (forward ? 10 : -10);
        if (target < 0) target = 0;
        if (npMedia.duration && target > (int32_t)npMedia.duration) target = npMedia.duration;
        ok = npCall(media.entity, "media_player.media_seek", "seek_position", HA_DATA_NUMBER,
                    nullptr, (float)target);
        if (ok) {
          npMedia.position = (uint32_t)target;
          npMedia.positionAtMs = millis();
          npDirty = true;
        }
      } else {
        ok = npSendKey(media, npMedia, forward ? NPK_NEXT : NPK_PREVIOUS);
      }
      if (ok) npRequestRefresh(true, false);
      break;
    }
    case NP_ACT_VOLUME_DOWN:
      npSendKey(volume, npVolume, NPK_VOLUME_DOWN);
      break;
    case NP_ACT_VOLUME_UP:
      npSendKey(volume, npVolume, NPK_VOLUME_UP);
      break;
    case NP_ACT_MUTE:
      if (npSendKey(volume, npVolume, NPK_MUTE) && !npVolume.guessed) {
        npVolume.muted = !npVolume.muted;
        npDirty = true;
      }
      break;
    case NP_ACT_VOLUME_POWER:
      if (npSendKey(volume, npVolume, NPK_POWER_ON)) npRequestRefresh(false, true);
      break;
    case NP_ACT_MEDIA_POWER:
      if (npSendKey(media, npMedia, NPK_POWER_ON)) npRequestRefresh(true, false);
      break;
    case NP_ACT_SOURCE:
      if (npSettings.allowInput && npSelectInput(index)) npRequestRefresh(false, true);
      break;
    case NP_ACT_SOUND_MODE:
      if (!npSettings.allowSoundMode || index >= npVolume.soundModeCount) break;
      if (volume.type == NP_SRC_HA &&
          npCall(volume.entity, "media_player.select_sound_mode", "sound_mode", HA_DATA_TEXT,
                 npVolume.soundModes[index])) {
        strlcpy(npVolume.soundModeSelected, npVolume.soundModes[index],
                sizeof(npVolume.soundModeSelected));
        strlcpy(npVolume.soundMode, npVolume.soundModes[index], sizeof(npVolume.soundMode));
        npDirty = true;
        npRequestRefresh(false, true);
      }
      break;
    case NP_ACT_SHOW_RECEIVER:
      npShowReceiverPanel(true);
      break;
    case NP_ACT_SHOW_MEDIA:
      npShowReceiverPanel(false);
      break;
    default:
      break;
  }
}

/* Whether a command is one of the half's mapped keys, and which. */
static int8_t npMappedKeyFor(const NpSourceSettings &half, const DeviceCommand &command) {
  if (!half.keysDevice[0] || !command.id[0]) return -1;
  Device *device = npFindDevice(half.keysDevice);
  if (!device || &command < &device->commands[0] ||
      &command >= &device->commands[device->commandCount]) return -1;
  for (uint8_t k = 0; k < NPK_COUNT; k++) {
    if (half.keys[k][0] && strcmp(half.keys[k], command.id) == 0) return (int8_t)k;
  }
  return -1;
}

/* Whether a command reads as a volume key, wherever it is going: "Volume Up",
   "VOL-", "Mute", a Roku's remote volume_up key, a Homebridge VolumeSelector.
   Returns the pop-up's action text, or nullptr. */
static const char *npVolumeKeyAction(const DeviceCommand &command) {
  auto classify = [](const char *text) -> const char * {
    if (!text || !text[0]) return nullptr;
    char lower[48];
    size_t n = 0;
    for (const char *c = text; *c && n < sizeof(lower) - 1; c++) lower[n++] = (char)tolower((unsigned char)*c);
    lower[n] = '\0';
    if (strstr(lower, "mute")) return "Mute";
    bool volume = strstr(lower, "vol") != nullptr;
    if (!volume) return nullptr;
    if (strstr(lower, "up") || strchr(lower, '+')) return "Volume up";
    if (strstr(lower, "down") || strchr(lower, '-')) return "Volume down";
    return "Volume";
  };
  if (command.kind == DeviceCommand::HOMEASSISTANT && command.haService) {
    const char *service = command.haService;
    if (!strncmp(service, "media_player.volume_", 20)) {
      if (!strcmp(service + 20, "up")) return "Volume up";
      if (!strcmp(service + 20, "down")) return "Volume down";
      if (!strcmp(service + 20, "mute")) return "Mute";
      return "Volume";
    }
    // remote.send_command with command: volume_up (a Roku, an Apple TV)
    if (!strcmp(service, "remote.send_command")) {
      const char *action = classify(command.haDataText);
      if (action) return action;
    }
  }
  if (command.kind == DeviceCommand::HOMEBRIDGE) {
    const char *c = command.homebridgeCharacteristic;
    if (!strcmp(c, "VolumeSelector")) return command.homebridgeValue >= 0.5f ? "Volume down" : "Volume up";
    if (!strcmp(c, "Mute")) return "Mute";
  }
  return classify(command.label);
}

/*
  Every command the remote sends passes through here once sent, whichever
  page, key or transport it came from - so a hardware volume key mapped to
  the receiver brings up the pop-up just as the widget's own keys do.
*/
/* Which named widget the volume pop-up speaks for: the one on the current
   activity's page, else the one most recently on screen, else the first. */
uint8_t npPopupSetupFor() {
  if (activityTiles && activityTileCounts && activeActivity >= 0 &&
      activeActivity < (int)ACTIVITY_COUNT) {
    for (uint8_t t = 0; t < activityTileCounts[activeActivity]; t++) {
      const Tile &tile = activityTiles[activeActivity][t];
      if (tile.kind == Tile::WIDGET && tile.widgetKind == WIDGET_NOWPLAYING &&
          tile.widgetCustom < npSetupCount) return tile.widgetCustom;
    }
  }
  if (npLastShownSetup >= 0 && npLastShownSetup < npSetupCount) return (uint8_t)npLastShownSetup;
  return 0;
}

/* For the current setup: whether a sent command reached one of its media
   sources or its audio half, and what the pop-up should say. */
static void npMatchCommand(const DeviceCommand &command, bool &forMedia, bool &forVolume,
                           const char *&action) {
  const NpSourceSettings &volume = npSettings.volume;
  int8_t volumeKey = npMappedKeyFor(volume, command);
  forVolume = volumeKey >= 0;
  forMedia = false;
  action = nullptr;
  for (uint8_t m = 0; m < npCur->mediaCount; m++) {
    if (npMappedKeyFor(npCur->media[m], command) >= 0) forMedia = true;
  }
  if (volumeKey == NPK_VOLUME_UP) action = "Volume up";
  else if (volumeKey == NPK_VOLUME_DOWN) action = "Volume down";
  else if (volumeKey == NPK_MUTE) action = "Mute";

  if (command.kind == DeviceCommand::HOMEASSISTANT && command.haEntityId && command.haService &&
      strncmp(command.haService, "media_player.", 13) == 0) {
    const char *service = command.haService + 13;
    for (uint8_t m = 0; m < npCur->mediaCount; m++) {
      const NpSourceSettings &media = npCur->media[m];
      if (media.type == NP_SRC_HA && media.entity[0] && !strcmp(command.haEntityId, media.entity)) {
        forMedia = true;
      }
    }
    if (volume.type == NP_SRC_HA && volume.entity[0] && !strcmp(command.haEntityId, volume.entity)) {
      forVolume = true;
      if (!strcmp(service, "volume_up")) action = "Volume up";
      else if (!strcmp(service, "volume_down")) action = "Volume down";
      else if (!strcmp(service, "volume_mute")) action = "Mute";
      else if (!strcmp(service, "volume_set")) action = "Volume";
    }
  }
  if (command.kind == DeviceCommand::HOMEBRIDGE) {
    for (uint8_t m = 0; m < npCur->mediaCount; m++) {
      const NpSourceSettings &media = npCur->media[m];
      if (media.type == NP_SRC_HOMEBRIDGE && !strcmp(command.homebridgeAccessoryId, media.accessory)) {
        forMedia = true;
      }
    }
    if (volume.type == NP_SRC_HOMEBRIDGE && !strcmp(command.homebridgeAccessoryId, volume.accessory)) {
      forVolume = true;
      const char *c = command.homebridgeCharacteristic;
      if (!strcmp(c, "VolumeSelector")) action = command.homebridgeValue >= 0.5f ? "Volume down" : "Volume up";
      else if (!strcmp(c, "Mute")) action = "Mute";
      else if (!strcmp(c, "Volume")) action = "Volume";
    }
  }
}

/*
  Every command the remote sends passes through here once sent, whichever
  page, key or transport it came from - so a hardware volume key mapped to
  the receiver brings up the pop-up just as the widget's own keys do.
*/
void nowPlayingNoteCommand(const DeviceCommand &command, bool sent) {
  if (!sent || !npStorageReady()) return;
  uint8_t keep = npCurIndex;
  uint8_t popupSetup = npPopupSetupFor();
  const char *popupAction = nullptr;
  for (uint8_t i = 0; i < npSetupCount; i++) {
    npUse(i);
    bool forMedia, forVolume;
    const char *action;
    npMatchCommand(command, forMedia, forVolume, action);
    // One remote per room: a volume key aimed anywhere - the TV's or the
    // Roku's own volume keys, which reach the receiver over HDMI-CEC - still
    // changes this room's volume. Shown for the widget the pop-up speaks for.
    if (i == popupSetup && !action && npHalfActive(npSettings.volume)) {
      action = npVolumeKeyAction(command);
      if (action) forVolume = true;
    }
    if (forMedia) npRequestRefresh(true, false);
    if (forVolume) npRequestRefresh(false, true);
    if (i == popupSetup) popupAction = action;
  }
  npUse(keep);
  if (popupAction) {
    npPopupSetupIndex = popupSetup;
    npShowVolumePopup(popupAction);
  }
}

/* -------------------------------------------------------------- faces */

/* The setup a face being built belongs to, for its keys. */
uint8_t npBuildingSetup = 0;

static void npActionEvent(lv_event_t *event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
  uintptr_t data = (uintptr_t)lv_event_get_user_data(event);
  npPendingSetup = (uint8_t)((data >> 16) & 0xFF);
  npPendingIndex = (uint8_t)((data >> 8) & 0xFF);
  npPendingAction = (uint8_t)(data & 0xFF);
  lastWakeMs = millis();
}

static lv_obj_t *npBox(lv_obj_t *parent, int x, int y, int w, int h) {
  lv_obj_t *box = lv_obj_create(parent);
  lv_obj_remove_style_all(box);
  lv_obj_set_pos(box, x, y);
  lv_obj_set_size(box, w, h);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  return box;
}

/* A key inside the expanded widget. Clickable, so a press on it never
   reaches the overlay underneath and closes the widget. */
static lv_obj_t *npKey(lv_obj_t *parent, int x, int y, int w, int h, const char *text,
                       const lv_font_t *font, uint8_t action, uint8_t index = 0,
                       lv_obj_t **labelOut = nullptr, bool round = false) {
  lv_obj_t *key = lv_obj_create(parent);
  lv_obj_remove_style_all(key);
  lv_obj_set_pos(key, x, y);
  lv_obj_set_size(key, w, h);
  lv_obj_set_style_radius(key, round ? LV_RADIUS_CIRCLE : 7, 0);
  lv_obj_set_style_bg_color(key, round ? npAccent() : npKeyColour(), 0);
  lv_obj_set_style_bg_opa(key, round ? LV_OPA_COVER : LV_OPA_80, 0);
  lv_obj_set_style_bg_color(key, lvRgb(70, 90, 115), LV_STATE_PRESSED);
  lv_obj_add_flag(key, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(key, LV_OBJ_FLAG_SCROLLABLE);
  // A little touch slack round every key; they sit 6px apart. (The row
  // holding them gets the same, or LVGL never looks past its edge.)
  lv_obj_set_ext_click_area(key, 3);
  lv_obj_add_event_cb(key, npActionEvent, LV_EVENT_CLICKED,
                      (void *)(uintptr_t)(((uintptr_t)npBuildingSetup << 16) |
                                          ((uintptr_t)index << 8) | action));
  lv_obj_t *label = lv_label_create(key);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, round ? lvRgb(16, 22, 31) : lvRgb(201, 212, 224), 0);
  lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
  lv_obj_set_style_max_width(label, w - 6, 0);
  lv_obj_center(label);
  lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
  if (labelOut) *labelOut = label;
  return key;
}

static void npSetKeySelected(lv_obj_t *key, bool selected) {
  if (!key || !lv_obj_is_valid(key)) return;
  lv_obj_set_style_bg_color(key, selected ? npAccent() : npKeyColour(), 0);
  lv_obj_set_style_bg_opa(key, selected ? LV_OPA_COVER : LV_OPA_80, 0);
  lv_obj_t *label = lv_obj_get_child(key, 0);
  if (label) lv_obj_set_style_text_color(label,
    selected ? lvRgb(16, 22, 31) : lvRgb(201, 212, 224), 0);
}

static lv_obj_t *npTrack(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t colour,
                         lv_obj_t **fillOut) {
  lv_obj_t *track = npBox(parent, x, y, w, h);
  lv_obj_set_style_radius(track, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(track, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(track, LV_OPA_20, 0);
  lv_obj_t *fill = npBox(track, 0, 0, 0, h);
  lv_obj_set_style_radius(fill, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(fill, colour, 0);
  lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, 0);
  *fillOut = fill;
  return track;
}

static lv_obj_t *npScrollingLabel(lv_obj_t *parent, int x, int y, int w, const lv_font_t *font,
                                  lv_color_t colour, lv_text_align_t align) {
  lv_obj_t *label = makeWidgetLabel(parent, "", x, y, font, colour, w, align);
  lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_anim_speed(label, 22, 0);
  return label;
}

static void npBuildArt(NowPlayingUi *ui, lv_obj_t *parent, int x, int y, int size) {
  ui->artSize = (int16_t)size;
  ui->artBox = npBox(parent, x, y, size, size);
  lv_obj_set_style_radius(ui->artBox, size >= 80 ? 10 : 6, 0);
  lv_obj_set_style_bg_color(ui->artBox, lvRgb(58, 47, 85), 0);
  lv_obj_set_style_bg_opa(ui->artBox, LV_OPA_COVER, 0);
  lv_obj_set_style_clip_corner(ui->artBox, true, 0);
  ui->artGlyph = makeLabel(ui->artBox, LV_SYMBOL_VIDEO, 0, 0,
                           size >= 80 ? &lv_font_montserrat_24 : &lv_font_montserrat_16,
                           lvRgb(185, 174, 240));
  lv_obj_center(ui->artGlyph);
  ui->art = lv_img_create(ui->artBox);
  lv_obj_clear_flag(ui->art, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(ui->art, LV_OBJ_FLAG_HIDDEN);
}

static void npDeleted(lv_event_t *event) {
  NowPlayingUi *ui = (NowPlayingUi *)lv_event_get_user_data(event);
  if (ui) lv_mem_free(ui);
}

static void npBuildReceiverPanel(NowPlayingUi *ui, lv_obj_t *parent, int width, int height,
                                 bool withBack);

/*
  Builds the face into `parent`. Large tile 224x96, slim 224x44, expanded
  228x268. Labels are written by refreshNowPlayingUi().
*/
static void npSetHidden(lv_obj_t *obj, bool hidden);
bool nowPlayingExpandedOpen();

/* The transport row (back, play/pause, forward) centred at y, keys h high. */
static void npBuildTransport(NowPlayingUi *ui, lv_obj_t *panel, int width, int y, int h) {
  ui->transport = npBox(panel, 0, y, width, h);
  lv_obj_set_ext_click_area(ui->transport, 3);
  int side = h - 6;
  npKey(ui->transport, width / 2 - 78, 3, 50, side, LV_SYMBOL_PREV, &lv_font_montserrat_14,
        NP_ACT_BACK, 0, &ui->backLabel);
  npKey(ui->transport, width / 2 - h / 2, 0, h, h, LV_SYMBOL_PLAY, &lv_font_montserrat_16,
        NP_ACT_PLAY_PAUSE, 0, &ui->playLabel, true);
  npKey(ui->transport, width / 2 + 28, 3, 50, side, LV_SYMBOL_NEXT, &lv_font_montserrat_14,
        NP_ACT_FORWARD, 0, &ui->forwardLabel);
  ui->mediaPowerBtn = npKey(panel, width / 2 - 50, y + 2, 100, h - 4,
                            LV_SYMBOL_POWER " Turn on", &lv_font_montserrat_12,
                            NP_ACT_MEDIA_POWER);
  lv_obj_add_flag(ui->mediaPowerBtn, LV_OBJ_FLAG_HIDDEN);
}

/* The volume row of the full face: label and level, then - mute + Receiver. */
static void npBuildVolumeRow(NowPlayingUi *ui, lv_obj_t *panel, int width, int y) {
  const lv_color_t muted = widgetMutedColour();
  lv_obj_t *line = glyphBar(panel, 10, y, width - 20, 1, 0, lv_color_white());
  lv_obj_set_style_bg_opa(line, LV_OPA_20, 0);
  ui->volIcon = makeLabel(panel, LV_SYMBOL_VOLUME_MAX, 12, y + 6, &lv_font_montserrat_12,
                          npVolumeColour());
  ui->volLabel = makeWidgetLabel(panel, "", 30, y + 6, &lv_font_montserrat_12, muted,
                                 width - 30 - 90);
  ui->volValue = makeWidgetLabel(panel, "--", width - 92, y + 2, &lv_font_montserrat_18,
                                 textPrimary(), 80, LV_TEXT_ALIGN_RIGHT);
  bool receiver = npSettings.allowInput || npSettings.allowSoundMode;
  ui->volKeys = npBox(panel, 0, y + 23, width, 28);
  lv_obj_set_ext_click_area(ui->volKeys, 3);
  int keyW = receiver ? 44 : (width - 24 - 12) / 3;
  int x = 12;
  npKey(ui->volKeys, x, 0, keyW, 27, LV_SYMBOL_MINUS, &lv_font_montserrat_12, NP_ACT_VOLUME_DOWN);
  x += keyW + 6;
  npKey(ui->volKeys, x, 0, keyW, 27, LV_SYMBOL_MUTE, &lv_font_montserrat_12, NP_ACT_MUTE, 0,
        &ui->muteLabel);
  x += keyW + 6;
  npKey(ui->volKeys, x, 0, keyW, 27, LV_SYMBOL_PLUS, &lv_font_montserrat_12, NP_ACT_VOLUME_UP);
  x += keyW + 6;
  if (receiver) {
    ui->receiverBtn = npKey(ui->volKeys, x, 0, width - 12 - x, 27,
                            npSettings.allowInput ? "Inputs " LV_SYMBOL_RIGHT
                                                  : "Sound " LV_SYMBOL_RIGHT,
                            &lv_font_montserrat_12, NP_ACT_SHOW_RECEIVER);
  }
  ui->volPowerBtn = npKey(panel, 12, y + 24, width - 24, 24, LV_SYMBOL_POWER " Turn on",
                          &lv_font_montserrat_12, NP_ACT_VOLUME_POWER);
  lv_obj_add_flag(ui->volPowerBtn, LV_OBJ_FLAG_HIDDEN);
}

/*
  Two and three rows: one layout, three rows being the same thing with more
  room and larger type. The media half's pieces move to suit what the player
  actually reports - without artwork the text takes the whole width; without
  a position the progress row is dropped and the text sits lower.
*/
struct NpFlowMetrics {
  const lv_font_t *title;
  const lv_font_t *line;
  int titleH;      // line height of the title font
  int lineH;
  int art;         // artwork side, with and without a progress row
  int artTimed;
};

static NpFlowMetrics npFlowMetrics(const NowPlayingUi *ui) {
  if (ui->layout == NP_LAYOUT_THREE) {
    return { &lv_font_montserrat_20, &lv_font_montserrat_14, 24, 17, 64, 52 };
  }
  return { &lv_font_montserrat_16, &lv_font_montserrat_12, 20, 15, 40, 30 };
}

static void npReflow(NowPlayingUi *ui, bool art, bool timed) {
  if (ui->layout != NP_LAYOUT_TWO && ui->layout != NP_LAYOUT_THREE) return;
  if (!ui->hasMedia || !ui->mediaPanel) return;
  if (ui->flowArt == (int8_t)art && ui->flowTimed == (int8_t)timed) return;
  ui->flowArt = (int8_t)art;
  ui->flowTimed = (int8_t)timed;
  const NpFlowMetrics f = npFlowMetrics(ui);
  const int w = ui->width;
  const int mediaH = lv_obj_get_height(ui->mediaPanel);
  const int progressH = timed ? 15 : 0;
  /*
    "Show artwork" off: the text is centred and a size larger, where the
    panel has the height for it (two rows with a progress bar does not).
  */
  const bool plain = !npSettings.artwork;
  const lv_font_t *titleFont = f.title;
  const lv_font_t *lineFont = f.line;
  int titleH = f.titleH, lineH = f.lineH;
  if (plain) {
    bool roomy = ui->layout == NP_LAYOUT_THREE || !ui->hasVolume;
    const lv_font_t *bigTitle = roomy ? &lv_font_montserrat_22 : &lv_font_montserrat_18;
    const lv_font_t *bigLine = roomy ? &lv_font_montserrat_16 : &lv_font_montserrat_14;
    int bigTitleH = roomy ? 27 : 22, bigLineH = roomy ? 20 : 17;
    if (bigTitleH + bigLineH + progressH <= mediaH - 4) {
      titleFont = bigTitle; lineFont = bigLine; titleH = bigTitleH; lineH = bigLineH;
    }
  }
  lv_obj_set_style_text_font(ui->title, titleFont, 0);
  lv_obj_set_style_text_font(ui->subtitle, lineFont, 0);
  lv_obj_set_style_text_align(ui->title, plain ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
  lv_obj_set_style_text_align(ui->subtitle, plain ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
  const int blockH = titleH + lineH + progressH;
  int artSize = timed ? f.artTimed : f.art;
  // Media only: the artwork can grow, but not past the 96px it is stored at.
  if (!ui->hasVolume) artSize = min(mediaH - 16, min((int)NP_ART_SIZE, artSize * 2));
  int top = max(4, (mediaH - max(blockH, art ? artSize : 0)) / 2);
  npSetHidden(ui->artBox, !art);
  if (art && ui->artBox) {
    lv_obj_set_pos(ui->artBox, 10, (mediaH - artSize) / 2);
    lv_obj_set_size(ui->artBox, artSize, artSize);
    ui->artSize = (int16_t)artSize;
    ui->artShown = (const void *)1;   // re-apply the zoom for the new size
  }
  int textX = art ? 10 + artSize + 10 : 10;
  int textW = w - textX - 10;
  int textY = art ? (mediaH - blockH) / 2 : top;
  lv_obj_set_pos(ui->title, textX, textY);
  lv_obj_set_width(ui->title, textW);
  lv_obj_set_pos(ui->subtitle, textX, textY + titleH);
  lv_obj_set_width(ui->subtitle, textW);
  if (timed) {
    // On one line: elapsed, the bar, remaining.
    int rowY = textY + titleH + lineH + 1;
    lv_obj_set_pos(ui->left, textX, rowY);
    lv_obj_set_pos(ui->right, textX + textW - 40, rowY);
    ui->trackWidth = (int16_t)(textW - 84);
    lv_obj_set_pos(ui->track, textX + 42, rowY + 5);
    lv_obj_set_width(ui->track, ui->trackWidth);
  }
}

static void npBuildMediaText(NowPlayingUi *ui, lv_obj_t *panel) {
  const lv_color_t muted = widgetMutedColour();
  const NpFlowMetrics f = npFlowMetrics(ui);
  if (npSettings.artwork) npBuildArt(ui, panel, 10, 6, f.art);
  ui->title = npScrollingLabel(panel, 10, 8, ui->width - 20, f.title, textPrimary(),
                               LV_TEXT_ALIGN_LEFT);
  ui->subtitle = makeWidgetLabel(panel, "", 10, 29, f.line, muted, ui->width - 20);
  ui->track = npTrack(panel, 52, 50, 120, 3, npAccent(), &ui->fill);
  ui->trackWidth = 120;
  ui->left = makeWidgetLabel(panel, "", 10, 45, &lv_font_montserrat_10, muted, 40);
  ui->right = makeWidgetLabel(panel, "", ui->width - 50, 45, &lv_font_montserrat_10, muted, 40,
                              LV_TEXT_ALIGN_RIGHT);
}

/* The volume half of the two- and three-row faces: icon, name over input and
   sound mode, the level large on the right. */
static void npBuildVolumeBlock(NowPlayingUi *ui, lv_obj_t *parent, int y, int h, bool big) {
  const lv_color_t muted = widgetMutedColour();
  const int w = ui->width;
  const int nameH = big ? 22 : 18;
  const int detailH = big ? 17 : 15;
  int nameY = y + (h - nameH - detailH) / 2;
  ui->volIcon = makeLabel(parent, LV_SYMBOL_VOLUME_MAX, 10, nameY + (nameH + detailH) / 2 - (big ? 11 : 9),
                          big ? &lv_font_montserrat_20 : &lv_font_montserrat_16, npVolumeColour());
  int textX = big ? 38 : 34;
  ui->volLabel = makeWidgetLabel(parent, "", textX, nameY,
                                 big ? &lv_font_montserrat_18 : &lv_font_montserrat_14,
                                 textPrimary(), w - textX - 100);
  ui->volDetail = makeWidgetLabel(parent, "", textX, nameY + nameH,
                                  big ? &lv_font_montserrat_14 : &lv_font_montserrat_12,
                                  muted, w - textX - 100);
  ui->volValue = makeWidgetLabel(parent, "--", w - 104, y + (h - 28) / 2, &lv_font_montserrat_24,
                                 textPrimary(), 94, LV_TEXT_ALIGN_RIGHT);
}

/*
  Builds the face into `parent`; refreshNowPlayingUi() writes the labels.
  The layout follows the height: one row, two, three, or the full face -
  transport keys and volume keys included - at four or five rows and in the
  expanded view.
*/
/*
  The full face with "Show artwork" off: title and artist/album centred, a
  size larger, in the space the artwork had. The second line wraps to two
  lines so artist and album both fit.
*/
static void npBuildPlainText(NowPlayingUi *ui, lv_obj_t *panel, int width, int top, int height,
                             bool stacked) {
  const lv_font_t *titleFont = stacked ? &lv_font_montserrat_22 : &lv_font_montserrat_20;
  const int titleH = stacked ? 27 : 24;
  const int lineH = 17;                       // montserrat 14
  const int lines = height >= titleH + 4 + lineH * 2 ? 2 : 1;
  const int blockH = titleH + 4 + lineH * lines;
  int y = top + max(0, (height - blockH) / 2);
  ui->title = npScrollingLabel(panel, 12, y, width - 24, titleFont, textPrimary(),
                               LV_TEXT_ALIGN_CENTER);
  ui->subtitle = makeWidgetLabel(panel, "", 12, y + titleH + 4, &lv_font_montserrat_14,
                                 widgetMutedColour(), width - 24, LV_TEXT_ALIGN_CENTER);
  if (lines == 2) {
    lv_label_set_long_mode(ui->subtitle, LV_LABEL_LONG_DOT);
    lv_obj_set_height(ui->subtitle, lineH * 2);
  }
}

NowPlayingUi *buildNowPlayingFace(lv_obj_t *parent, int width, int height, bool expanded,
                                  bool slim, uint8_t setup) {
  if (!npUse(setup)) return nullptr;
  setup = npCurIndex;   // an id that no longer exists falls back to the first
  NowPlayingUi *ui = (NowPlayingUi *)lv_mem_alloc(sizeof(NowPlayingUi));
  if (!ui) return nullptr;
  memset(ui, 0, sizeof(*ui));
  ui->setup = setup;
  npBuildingSetup = setup;
  npLastShownSetup = (int8_t)setup;
  ui->expanded = expanded;
  ui->slim = slim && !expanded;
  ui->layout = expanded || height >= 190 ? NP_LAYOUT_FULL
             : ui->slim || height < 70 ? NP_LAYOUT_SLIM
             : height < 120 ? NP_LAYOUT_TWO : NP_LAYOUT_THREE;
  ui->hasMedia = npHalfActive(npCurMedia);
  ui->hasVolume = npHalfActive(npSettings.volume);
  ui->width = (int16_t)width;
  ui->height = (int16_t)height;
  ui->rxListHash = 0xFFFFFFFFUL;
  ui->flowArt = ui->flowTimed = -1;
  lv_obj_add_event_cb(parent, npDeleted, LV_EVENT_DELETE, ui);
  const lv_color_t muted = widgetMutedColour();

  if (!ui->hasMedia && !ui->hasVolume) {
    int y = ui->layout == NP_LAYOUT_SLIM ? 6 : height / 2 - 20;
    makeWidgetLabel(parent, "Now Playing", 0, y, &lv_font_montserrat_14,
                    textPrimary(), width, LV_TEXT_ALIGN_CENTER);
    makeWidgetLabel(parent, "Choose the players in WebConfig", 0, y + 18,
                    &lv_font_montserrat_10, muted, width, LV_TEXT_ALIGN_CENTER);
    return ui;
  }

  if (ui->layout == NP_LAYOUT_SLIM) {
    // One row: artwork, title and app, the level on the right.
    int textX = 10;
    if (ui->hasMedia) {
      if (npSettings.artwork) {
        npBuildArt(ui, parent, 6, 6, 32);
        textX = 46;
      }
      int textW = width - textX - (ui->hasVolume ? 84 : 8);
      ui->title = npScrollingLabel(parent, textX, 5, textW, &lv_font_montserrat_14,
                                   textPrimary(), LV_TEXT_ALIGN_LEFT);
      ui->subtitle = makeWidgetLabel(parent, "", textX, 24, &lv_font_montserrat_10, muted, textW);
    } else {
      ui->volIcon = makeLabel(parent, LV_SYMBOL_VOLUME_MAX, 10, 13, &lv_font_montserrat_16,
                              npVolumeColour());
      ui->volLabel = makeWidgetLabel(parent, "", 34, 5, &lv_font_montserrat_14, textPrimary(),
                                     width - 34 - 92);
      ui->volDetail = makeWidgetLabel(parent, "", 34, 24, &lv_font_montserrat_10, muted,
                                      width - 34 - 92);
    }
    if (ui->hasVolume) {
      ui->volValue = makeWidgetLabel(parent, "--", width - 90, 10, &lv_font_montserrat_20,
                                     textPrimary(), 82, LV_TEXT_ALIGN_RIGHT);
    }
    return ui;
  }

  if (ui->layout == NP_LAYOUT_TWO || ui->layout == NP_LAYOUT_THREE) {
    bool three = ui->layout == NP_LAYOUT_THREE;
    if (ui->hasMedia) {
      // The media half takes a little over half; the volume half the rest.
      int mediaH = ui->hasVolume ? (three ? 84 : 52) : height;
      ui->mediaPanel = npBox(parent, 0, 0, width, mediaH);
      npBuildMediaText(ui, ui->mediaPanel);
      if (ui->hasVolume) {
        lv_obj_t *line = glyphBar(parent, 10, mediaH, width - 20, 1, 0, lv_color_white());
        lv_obj_set_style_bg_opa(line, LV_OPA_20, 0);
        npBuildVolumeBlock(ui, parent, mediaH + 1, height - mediaH - 1, three);
      }
      npReflow(ui, false, false);
    } else {
      // Volume only: the whole tile.
      npBuildVolumeBlock(ui, parent, 0, height, true);
    }
    return ui;
  }

  // The full face: four or five rows, or the expanded view.
  if (ui->hasMedia) {
    ui->mediaPanel = npBox(parent, 0, 0, width, height);
    ui->tag = makeWidgetLabel(ui->mediaPanel, "", 12, 7, &lv_font_montserrat_10, muted,
                              width - 44);
    if (expanded) makeLabel(ui->mediaPanel, LV_SYMBOL_CLOSE, width - 22, 5, &lv_font_montserrat_12, muted);
    int volumeH = ui->hasVolume ? 52 : 0;
    if (height >= 240) {
      // Stacked: artwork centred, title and progress under it.
      int art = height >= 264 ? NP_ART_SIZE : 80;
      int y = 22 + art + 4;
      if (npSettings.artwork) {
        npBuildArt(ui, ui->mediaPanel, (width - art) / 2, 22, art);
        ui->title = npScrollingLabel(ui->mediaPanel, 12, y, width - 24, &lv_font_montserrat_16,
                                     textPrimary(), LV_TEXT_ALIGN_CENTER);
        ui->subtitle = makeWidgetLabel(ui->mediaPanel, "", 12, y + 20, &lv_font_montserrat_12,
                                       muted, width - 24, LV_TEXT_ALIGN_CENTER);
      } else {
        npBuildPlainText(ui, ui->mediaPanel, width, 22, art + 4 + 38 - 6, true);
      }
      y += 38;
      ui->trackWidth = (int16_t)(width - 32);
      ui->track = npTrack(ui->mediaPanel, 16, y, width - 32, 4, npAccent(), &ui->fill);
      ui->left = makeWidgetLabel(ui->mediaPanel, "", 16, y + 6, &lv_font_montserrat_10, muted, 60);
      ui->right = makeWidgetLabel(ui->mediaPanel, "", width - 76, y + 6, &lv_font_montserrat_10,
                                  muted, 60, LV_TEXT_ALIGN_RIGHT);
      int transportY = y + 18;
      int transportH = height - volumeH - transportY - 6;
      npBuildTransport(ui, ui->mediaPanel, width, transportY, constrain(transportH, 30, 38));
    } else {
      // Side by side: artwork left of the title, to fit four rows.
      int art = 56;
      if (npSettings.artwork) {
        npBuildArt(ui, ui->mediaPanel, 12, 22, art);
        ui->title = npScrollingLabel(ui->mediaPanel, 12 + art + 10, 26, width - art - 34,
                                     &lv_font_montserrat_16, textPrimary(), LV_TEXT_ALIGN_LEFT);
        ui->subtitle = makeWidgetLabel(ui->mediaPanel, "", 12 + art + 10, 48,
                                       &lv_font_montserrat_12, muted, width - art - 34);
      } else {
        npBuildPlainText(ui, ui->mediaPanel, width, 22, art + 4, false);
      }
      int y = 22 + art + 8;
      ui->trackWidth = (int16_t)(width - 32);
      ui->track = npTrack(ui->mediaPanel, 16, y, width - 32, 4, npAccent(), &ui->fill);
      ui->left = makeWidgetLabel(ui->mediaPanel, "", 16, y + 6, &lv_font_montserrat_10, muted, 60);
      ui->right = makeWidgetLabel(ui->mediaPanel, "", width - 76, y + 6, &lv_font_montserrat_10,
                                  muted, 60, LV_TEXT_ALIGN_RIGHT);
      int transportY = y + 18;
      npBuildTransport(ui, ui->mediaPanel, width, transportY,
                       constrain(height - volumeH - transportY - 6, 28, 36));
    }
    if (ui->hasVolume) npBuildVolumeRow(ui, ui->mediaPanel, width, height - volumeH);
  }
  if (ui->hasVolume) {
    npBuildReceiverPanel(ui, parent, width, height, ui->hasMedia);
    ui->rxShown = !ui->hasMedia;
    if (ui->hasMedia) lv_obj_add_flag(ui->rxPanel, LV_OBJ_FLAG_HIDDEN);
  }
  return ui;
}

static void npBuildReceiverPanel(NowPlayingUi *ui, lv_obj_t *parent, int width, int height,
                                 bool withBack) {
  const lv_color_t muted = widgetMutedColour();
  ui->rxPanel = npBox(parent, 0, 0, width, height);
  if (withBack) {
    npKey(ui->rxPanel, 6, 4, 104, 20, LV_SYMBOL_LEFT " Now playing", &lv_font_montserrat_10,
          NP_ACT_SHOW_MEDIA);
    ui->rxName = makeWidgetLabel(ui->rxPanel, "", 114, 8, &lv_font_montserrat_10, muted,
                                 width - 114 - 10, LV_TEXT_ALIGN_RIGHT);
  } else {
    ui->rxName = makeWidgetLabel(ui->rxPanel, "", 12, 8, &lv_font_montserrat_10, muted,
                                 width - 44);
    if (ui->expanded) makeLabel(ui->rxPanel, LV_SYMBOL_CLOSE, width - 22, 5, &lv_font_montserrat_12, muted);
  }
  ui->rxValue = makeWidgetLabel(ui->rxPanel, "--", 0, 28, &lv_font_montserrat_24, textPrimary(),
                                width, LV_TEXT_ALIGN_CENTER);
  ui->rxTrackWidth = (int16_t)(width - 40);
  npTrack(ui->rxPanel, 20, 60, width - 40, 5, npVolumeColour(), &ui->rxFill);
  ui->rxKeys = npBox(ui->rxPanel, 0, 72, width, 32);
  int keyW = (width - 24 - 12) / 3;
  npKey(ui->rxKeys, 12, 0, keyW, 30, LV_SYMBOL_MINUS, &lv_font_montserrat_14, NP_ACT_VOLUME_DOWN);
  npKey(ui->rxKeys, 12 + keyW + 6, 0, keyW, 30, LV_SYMBOL_MUTE " Mute", &lv_font_montserrat_12,
        NP_ACT_MUTE, 0, &ui->rxMuteLabel);
  npKey(ui->rxKeys, 12 + (keyW + 6) * 2, 0, keyW, 30, LV_SYMBOL_PLUS, &lv_font_montserrat_14,
        NP_ACT_VOLUME_UP);
  ui->rxPowerBtn = npKey(ui->rxPanel, 12, 72, width - 24, 30, LV_SYMBOL_POWER " Turn on",
                         &lv_font_montserrat_12, NP_ACT_VOLUME_POWER);
  lv_obj_add_flag(ui->rxPowerBtn, LV_OBJ_FLAG_HIDDEN);

  // The input and sound-mode pickers scroll; a drag here never closes the widget.
  ui->rxList = lv_obj_create(ui->rxPanel);
  lv_obj_remove_style_all(ui->rxList);
  lv_obj_set_pos(ui->rxList, 0, 110);
  lv_obj_set_size(ui->rxList, width, height - 112);
  lv_obj_set_style_pad_left(ui->rxList, 12, 0);
  lv_obj_set_style_pad_right(ui->rxList, 12, 0);
  lv_obj_set_style_pad_bottom(ui->rxList, 8, 0);
  lv_obj_set_flex_flow(ui->rxList, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_style_pad_row(ui->rxList, 5, 0);
  lv_obj_set_style_pad_column(ui->rxList, 6, 0);
  lv_obj_add_flag(ui->rxList, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_scroll_dir(ui->rxList, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(ui->rxList, LV_SCROLLBAR_MODE_ACTIVE);
}

/* Rebuilds the picker grids when the lists themselves change. */
static void npRebuildReceiverLists(NowPlayingUi *ui) {
  if (!ui->rxList || !lv_obj_is_valid(ui->rxList)) return;
  uint32_t hash = npVolume.listHash ^ (npSettings.allowInput ? 0x51u : 0) ^
                  (npSettings.allowSoundMode ? 0xA200u : 0) ^ ((uint32_t)npInputCount() << 20);
  if (npSettings.volume.keysDevice[0]) hash = npFnv(hash, npSettings.volume.keysDevice);
  if (hash == ui->rxListHash) return;
  ui->rxListHash = hash;
  lv_obj_clean(ui->rxList);
  ui->rxSourceCount = 0;
  ui->rxSoundCount = 0;
  ui->rxSourceText = nullptr;
  ui->rxSoundText = nullptr;
  const lv_color_t muted = widgetMutedColour();
  int inner = ui->width - 24;
  int half = (inner - 6) / 2;

  // One full-width button per input or sound mode, short or long.
  (void)half;
  auto keyWidth = [&](const char *) -> int { return inner; };

  auto heading = [&](const char *text) -> lv_obj_t * {
    lv_obj_t *label = makeWidgetLabel(ui->rxList, text, 0, 0, &lv_font_montserrat_10, muted, inner);
    lv_obj_add_flag(label, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
    return label;
  };

  uint8_t inputs = npInputCount();
  if (npSettings.allowInput && inputs) {
    heading("Input");
    for (uint8_t i = 0; i < inputs; i++) {
      lv_obj_t *key = npKey(ui->rxList, 0, 0, keyWidth(npInputLabel(i)), 26, npInputLabel(i),
                            &lv_font_montserrat_12, NP_ACT_SOURCE, i);
      if (i == 0) lv_obj_add_flag(key, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
      ui->rxSourceBtns[ui->rxSourceCount++] = key;
    }
  } else if (npVolume.source[0] || inputs) {
    ui->rxSourceText = heading("Input");
  }
  if (npSettings.allowSoundMode && npVolume.soundModeCount && npSettings.volume.type == NP_SRC_HA) {
    heading("Sound mode");
    for (uint8_t i = 0; i < npVolume.soundModeCount; i++) {
      lv_obj_t *key = npKey(ui->rxList, 0, 0, keyWidth(npVolume.soundModes[i]), 26,
                            npVolume.soundModes[i], &lv_font_montserrat_12, NP_ACT_SOUND_MODE, i);
      if (i == 0) lv_obj_add_flag(key, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
      ui->rxSoundBtns[ui->rxSoundCount++] = key;
    }
  } else if (npVolume.soundMode[0]) {
    ui->rxSoundText = heading("Sound mode");
  }
}

static void npSetHidden(lv_obj_t *obj, bool hidden) {
  if (!obj || !lv_obj_is_valid(obj)) return;
  if (hidden) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static void npSetFill(lv_obj_t *fill, int trackWidth, uint32_t permille) {
  if (!fill || !lv_obj_is_valid(fill)) return;
  if (permille > 1000) permille = 1000;
  lv_obj_set_width(fill, (int)((uint32_t)trackWidth * permille / 1000U));
}

static void npRefreshArt(NowPlayingUi *ui, bool show) {
  if (!ui->artBox || !lv_obj_is_valid(ui->artBox)) return;
  const void *source = show ? npMediaArtSource() : nullptr;
  if (source != ui->artShown) {
    ui->artShown = source;
    if (source) {
      lv_img_set_src(ui->art, source);
      lv_img_set_pivot(ui->art, 0, 0);
      uint16_t zoom = (uint16_t)((uint32_t)ui->artSize * 256U / NP_ART_SIZE);
      lv_img_set_zoom(ui->art, zoom);
      lv_obj_set_pos(ui->art, 0, 0);
      lv_obj_clear_flag(ui->art, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(ui->artGlyph, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(ui->art, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(ui->artGlyph, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

/* Input and sound mode (or the state), optionally after the receiver's name:
   "Den Denon - TV Audio - Dolby Atmos", "Muted - TV Audio". */
/*
  What the audio section says about itself. Three cases:
   - normal: the receiver's name, then its input and sound mode;
   - the same entry as the source on screen (the Onkyo playing AirPlay
     itself): no name or input again, just the sound mode;
   - "Hide label": nothing but "Muted" when muted.
  Off and offline always say so.
*/
static bool npAudioIsShownSource() {
  return npCur->mediaCount && npRt->shown < npCur->mediaCount &&
         npSameEntry(npCurMedia, npCur->volume);
}

static void npVolumeDetail(char *out, size_t size, bool withName) {
  const NpEntityState &v = npVolume;
  bool hide = npSettings.hideAudioLabel;
  bool same = !hide && npAudioIsShownSource();
  if (hide || same) withName = false;
  const char *name = npHalfName(npSettings.volume, v, "Receiver");
  bool muted = v.muted && !v.guessed;
  if (!v.valid) { snprintf(out, size, "%s%s", withName ? name : "", withName ? " - offline" : "Offline"); return; }
  if (npIsOff(v)) { snprintf(out, size, withName ? "%s is off" : "Off", name); return; }
  if (hide) { strlcpy(out, muted ? "Muted" : "", size); return; }
  String text = withName ? String(name) : String();
  if (muted && !withName) text = "Muted";
  if (v.source[0] && !same) { if (text.length()) text += " - "; text += v.source; }
  if (muted && withName) { text += " - Muted"; }
  else if (!muted && v.soundMode[0]) { if (text.length()) text += " - "; text += v.soundMode; }
  strlcpy(out, text.c_str(), size);
}

/*
  The two lines of media text. The title is what is playing, else the app,
  else the player; the line under it never repeats the title:
    "The Diplomat" / "Netflix - S2 E4 - The Ghost"
    "Apple TV"     / "Roku - Playing"     (the app is all a Roku reports)
*/
static void npMediaLines(const NpEntityState &m, char *title, size_t titleSize, char *line,
                         size_t lineSize, bool withPlayer) {
  bool off = npIsOff(m);
  const char *name = npHalfName(npCurMedia, m, "Media player");
  const char *status = !m.valid ? "Not reachable"
    : off ? "Off" : npStateIs(m, "idle") ? "Idle"
    : npStateIs(m, "paused") ? "Paused"
    : npIsPlaying(m) ? "Playing" : "";
  const char *app = m.app[0] ? m.app : m.source;   // a bare input stands in for an app
  if (!m.valid || off || (!m.title[0] && !app[0])) {
    strlcpy(title, name, titleSize);
    strlcpy(line, status, lineSize);
    return;
  }
  if (m.title[0]) {
    strlcpy(title, m.title, titleSize);
    const char *who = m.app[0] ? m.app : (withPlayer && !m.source[0] ? name : "");
    const char *what = m.subtitle[0] ? m.subtitle : (npStateIs(m, "paused") ? "Paused" : "");
    snprintf(line, lineSize, "%s%s%s", who, who[0] && what[0] ? " - " : "", what);
    return;
  }
  // Only the app is known.
  strlcpy(title, app, titleSize);
  snprintf(line, lineSize, "%s%s%s", strcmp(app, name) ? name : "",
           strcmp(app, name) && status[0] ? " - " : "", status);
}

void refreshNowPlayingUi(NowPlayingUi *ui) {
  if (!ui || !npUse(ui->setup)) return;
  npBuildingSetup = ui->setup;   // for the picker keys rebuilt below
  // Events and polls recolour these labels long after the page was drawn.
  TextThemeScope textScope(textThemeFor(ui->mediaPanel ? ui->mediaPanel : ui->volValue));
  char text[128];
  const bool full = ui->layout == NP_LAYOUT_FULL;

  if (ui->hasMedia) {
    const NpEntityState &m = npMedia;
    bool off = npIsOff(m);
    bool playing = npIsPlaying(m);
    char title[96], line[96];
    npMediaLines(m, title, sizeof(title), line, sizeof(line), !full);
    setWidgetLabelText(ui->title, title);
    if (full) {
      // The full face names the player above the artwork, so the line under
      // the title leaves it out.
      // The full face names the player above the artwork, with its input
      // when that isn't just the app again: "Deck Receiver - NETWORK".
      const char *name = npHalfName(npCurMedia, m, "Media player");
      if (m.valid && !off && m.source[0] && strcmp(m.source, m.app) && strcmp(m.source, name)) {
        snprintf(text, sizeof(text), "%s - %s", name, m.source);
        setWidgetLabelText(ui->tag, text);
      } else {
        setWidgetLabelText(ui->tag, name);
      }
    }
    setWidgetLabelText(ui->subtitle, line);

    bool timed = !off && m.hasPosition && m.duration > 0;
    bool art = npSettings.artwork && !off && m.valid && npMediaArtSource() != nullptr;
    npReflow(ui, art, timed);
    npSetHidden(ui->track, !timed);
    npSetHidden(ui->left, !timed);
    npSetHidden(ui->right, !timed);
    npSetHidden(ui->stateGlyph, !timed);
    if (timed) {
      uint32_t position = npMediaPosition();
      npSetFill(ui->fill, ui->trackWidth, (uint32_t)((uint64_t)position * 1000ULL / m.duration));
      formatWidgetClock(text, sizeof(text), position, false);
      setWidgetLabelText(ui->left, text);
      if (full) formatWidgetClock(text, sizeof(text), m.duration, false);
      else formatWidgetClock(text, sizeof(text), m.duration - position, true);
      setWidgetLabelText(ui->right, text);
      setWidgetLabelText(ui->stateGlyph, playing ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE);
    }
    // Two and three rows show artwork only when there is a picture; the
    // others keep a placeholder in its frame.
    if (ui->layout == NP_LAYOUT_TWO || ui->layout == NP_LAYOUT_THREE) npRefreshArt(ui, art);
    else npRefreshArt(ui, npSettings.artwork && !off && m.valid);

    if (full) {
      bool canTurnOn = off && m.valid && npHasKey(npCurMedia, NPK_POWER_ON) &&
                       (npCurMedia.type != NP_SRC_HA || (m.supported & NP_FEATURE_TURN_ON));
      npSetHidden(ui->transport, off);
      npSetHidden(ui->mediaPowerBtn, !canTurnOn);
      if (ui->playLabel) setWidgetLabelText(ui->playLabel, playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
      bool seek = npCurMedia.type == NP_SRC_HA && (m.supported & NP_FEATURE_SEEK) &&
                  m.hasPosition && !npCurMedia.keys[NPK_NEXT][0];
      if (ui->backLabel) setWidgetLabelText(ui->backLabel, seek ? "-10s" : LV_SYMBOL_PREV);
      if (ui->forwardLabel) setWidgetLabelText(ui->forwardLabel, seek ? "+10s" : LV_SYMBOL_NEXT);
    }
  }

  if (ui->hasVolume) {
    const NpEntityState &v = npVolume;
    bool off = npIsOff(v);
    bool muted = v.muted && !off && !v.guessed;
    char level[24];
    npFormatVolume(level, sizeof(level), v);
    const char *value = !v.valid ? "--" : off ? "Off" : v.hasVolume ? level : "";
    if (ui->volValue) {
      setWidgetLabelText(ui->volValue, value);
      // Muted dims the level rather than striking it through.
      lv_obj_set_style_text_color(ui->volValue, muted || off ? widgetMutedColour()
                                                             : textPrimary(), 0);
    }
    if (ui->volIcon) {
      setWidgetLabelText(ui->volIcon, off ? LV_SYMBOL_POWER
                                          : muted ? LV_SYMBOL_MUTE : LV_SYMBOL_VOLUME_MAX);
      lv_obj_set_style_text_color(ui->volIcon, off ? widgetMutedColour()
                                  : muted ? npMutedRed() : npVolumeColour(), 0);
    }
    bool nameShown = !npSettings.hideAudioLabel && !npAudioIsShownSource();
    if (ui->volDetail && nameShown) {
      // Name on one line, input and sound mode (or "Muted") under it.
      setWidgetLabelText(ui->volLabel, npHalfName(npSettings.volume, v, "Receiver"));
      npVolumeDetail(text, sizeof(text), false);
      setWidgetLabelText(ui->volDetail, text);
      lv_obj_set_style_text_color(ui->volLabel, textPrimary(), 0);
      lv_obj_set_style_text_color(ui->volDetail, muted ? npMutedRed() : widgetMutedColour(), 0);
    } else if (ui->volDetail) {
      // No name: what is left (sound mode, or "Muted") moves up into its place.
      npVolumeDetail(text, sizeof(text), false);
      setWidgetLabelText(ui->volLabel, text);
      setWidgetLabelText(ui->volDetail, "");
      lv_obj_set_style_text_color(ui->volLabel, muted ? npMutedRed() : widgetMutedColour(), 0);
    } else if (ui->volLabel) {
      npVolumeDetail(text, sizeof(text), true);
      setWidgetLabelText(ui->volLabel, text);
      lv_obj_set_style_text_color(ui->volLabel, muted ? npMutedRed() : widgetMutedColour(), 0);
    }

    if (full) {
      bool canTurnOn = off && v.valid && npHasKey(npSettings.volume, NPK_POWER_ON);
      npSetHidden(ui->volKeys, off);
      // When the audio is the player on screen, its own Turn on is enough.
      npSetHidden(ui->volPowerBtn, !canTurnOn || !ui->hasMedia || npAudioIsShownSource());
      if (ui->muteLabel) setWidgetLabelText(ui->muteLabel, muted ? LV_SYMBOL_VOLUME_MAX : LV_SYMBOL_MUTE);

      if (ui->rxPanel) {
        setWidgetLabelText(ui->rxName, npHalfName(npSettings.volume, v, "Receiver"));
        setWidgetLabelText(ui->rxValue, value[0] ? value : "Volume");
        lv_obj_set_style_text_color(ui->rxValue, muted ? npMutedRed() : textPrimary(), 0);
        npSetFill(ui->rxFill, ui->rxTrackWidth,
                  v.hasVolume && !off ? (uint32_t)(constrain(v.volume, 0.0f, 1.0f) * 1000.0f) : 0);
        npSetHidden(ui->rxKeys, off);
        npSetHidden(ui->rxPowerBtn, !canTurnOn);
        if (ui->rxMuteLabel) setWidgetLabelText(ui->rxMuteLabel,
          muted ? LV_SYMBOL_VOLUME_MAX " Unmute" : LV_SYMBOL_MUTE " Mute");
        npRebuildReceiverLists(ui);
        for (uint8_t i = 0; i < ui->rxSourceCount; i++) {
          npSetKeySelected(ui->rxSourceBtns[i], v.source[0] && strcasecmp(npInputLabel(i), v.source) == 0);
        }
        for (uint8_t i = 0; i < ui->rxSoundCount; i++) {
          npSetKeySelected(ui->rxSoundBtns[i],
                           strcmp(npVolume.soundModes[i], v.soundModeSelected) == 0);
        }
        if (ui->rxSourceText) {
          snprintf(text, sizeof(text), "Input:  %s", v.source[0] ? v.source : "--");
          setWidgetLabelText(ui->rxSourceText, text);
        }
        if (ui->rxSoundText) {
          snprintf(text, sizeof(text), "Sound mode:  %s", v.soundMode[0] ? v.soundMode : "--");
          setWidgetLabelText(ui->rxSoundText, text);
        }
      }
    }
  }
}

static void npShowReceiverPanelOn(WidgetInstance &instance, bool show);

void npShowReceiverPanel(bool show) {
  // The open widget if there is one, else any full-size one on the page.
  bool overlay = nowPlayingExpandedOpen();
  for (uint8_t i = 0; overlay && i < widgetExpandedInstanceCount; i++) {
    npShowReceiverPanelOn(widgetExpandedInstances[i], show);
  }
  for (uint8_t i = 0; !overlay && i < widgetInstanceCount; i++) {
    npShowReceiverPanelOn(widgetInstances[i], show);
  }
}

static void npShowReceiverPanelOn(WidgetInstance &instance, bool show) {
  if (instance.kind != WIDGET_NOWPLAYING || !instance.nowPlayingUi) return;
  if (instance.nowPlayingUi->setup != npCurIndex) return;   // the widget whose key it was
  if (!instance.card || !lv_obj_is_valid(instance.card)) return;
  NowPlayingUi *ui = instance.nowPlayingUi;
  if (!ui->rxPanel || !ui->mediaPanel) return;
  ui->rxShown = show;
  npSetHidden(ui->rxPanel, !show);
  npSetHidden(ui->mediaPanel, show);
  if (show) npRequestRefresh(false, true);
  refreshNowPlayingUi(ui);
}

/* ------------------------------------------------------------- pop-up */

char npPopupAction[24] = "";

static void npRefreshPopupFor();

static void npRefreshPopup() {
  if (!npPopup || !lv_obj_is_valid(npPopup) || !npStorageReady()) return;
  uint8_t keep = npCurIndex;
  npUse(npPopupSetupIndex);
  npRefreshPopupFor();
  npUse(keep);
}

static void npRefreshPopupFor() {
  const NpEntityState &v = npVolume;
  char level[24];
  npFormatVolume(level, sizeof(level), v);
  bool off = npIsOff(v);
  bool muted = v.muted && !off && !v.guessed;
  char name[80];
  snprintf(name, sizeof(name), "%s%s", npHalfName(npSettings.volume, v, "Receiver"),
           muted ? "  -  Muted" : "");
  setWidgetLabelText(npPopupName, name);
  // A receiver that cannot report a level still confirms the key.
  const char *value = !v.valid ? "--" : off && !v.guessed ? "Off"
                    : v.hasVolume ? level : npPopupAction;
  setWidgetLabelText(npPopupValue, value);
  lv_color_t accent = muted ? npMutedRed() : npVolumeColour();
  lv_obj_set_style_text_color(npPopupName, muted ? npMutedRed() : widgetMutedColour(), 0);
  lv_obj_set_style_text_color(npPopupValue, muted ? npMutedRed() : textPrimary(), 0);
  lv_obj_set_style_bg_color(npPopupFill, accent, 0);
  lv_obj_set_style_border_color(npPopup, muted ? lvRgb(92, 58, 58) : lvRgb(58, 74, 92), 0);
  lv_obj_t *track = lv_obj_get_parent(npPopupFill);
  npSetHidden(track, !v.hasVolume);
  npSetFill(npPopupFill, NP_POPUP_TRACK,
            v.hasVolume && !off ? (uint32_t)(constrain(v.volume, 0.0f, 1.0f) * 1000.0f) : 0);
}

void npHideVolumePopup() {
  if (npPopup && lv_obj_is_valid(npPopup)) lv_obj_del(npPopup);
  npPopup = nullptr;
  npPopupName = npPopupValue = npPopupFill = nullptr;
  npPopupUntilMs = 0;
}

bool nowPlayingFullOnScreen();

static void npShowVolumePopupFor(const char *action);

/* Shows the pop-up for the widget npPopupSetupIndex names. */
void npShowVolumePopup(const char *action) {
  if (!npStorageReady()) return;
  uint8_t keep = npCurIndex;
  npUse(npPopupSetupIndex);
  npShowVolumePopupFor(action);
  npUse(keep);
}

static void npShowVolumePopupFor(const char *action) {
  if (!npSettings.volumePopup || !npHalfActive(npSettings.volume)) {
    Serial.printf("Now Playing: no pop-up for %s (%s)\n", action ? action : "volume",
                  !npSettings.volumePopup ? "switched off" : "no volume device set");
    return;
  }
  // The open widget, or a full-size one on the page, already shows the level.
  if (nowPlayingFullOnScreen()) {
    Serial.printf("Now Playing: no pop-up for %s (the full widget is on screen)\n",
                  action ? action : "volume");
    return;
  }
  if (!npPopup) Serial.printf("Now Playing: pop-up for %s\n", action ? action : "volume");
  strlcpy(npPopupAction, action ? action : "Volume", sizeof(npPopupAction));
  npPopupUntilMs = millis() + 2200UL;
  if (!npPopup || !lv_obj_is_valid(npPopup)) {
    npPopup = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(npPopup);
    lv_obj_set_size(npPopup, 200, 78);
    lv_obj_align(npPopup, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_radius(npPopup, 14, 0);
    lv_obj_set_style_bg_color(npPopup, lvRgb(28, 38, 51), 0);
    lv_obj_set_style_bg_opa(npPopup, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(npPopup, 1, 0);
    lv_obj_set_style_border_color(npPopup, lvRgb(58, 74, 92), 0);
    lv_obj_clear_flag(npPopup, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(npPopup, LV_OBJ_FLAG_SCROLLABLE);
    npPopupName = makeWidgetLabel(npPopup, "", 8, 8, &lv_font_montserrat_10, widgetMutedColour(),
                                  184, LV_TEXT_ALIGN_CENTER);
    npPopupValue = makeWidgetLabel(npPopup, "--", 0, 22, &lv_font_montserrat_24, textPrimary(),
                                   200, LV_TEXT_ALIGN_CENTER);
    npTrack(npPopup, 12, 60, NP_POPUP_TRACK, 6, npVolumeColour(), &npPopupFill);
  }
  npRefreshPopup();
}

/* ------------------------------------------------------- the widget host */

bool nowPlayingExpandedOpen() {
  if (!widgetExpandedOverlay || widgetExpandedClosing) return false;
  for (uint8_t i = 0; i < widgetExpandedInstanceCount; i++) {
    if (widgetExpandedInstances[i].kind == WIDGET_NOWPLAYING) return true;
  }
  return false;
}

/* Whether the pop-up's widget is already on screen at full size, showing
   the level itself. */
bool nowPlayingFullOnScreen() {
  uint8_t setup = npPopupSetupIndex;
  if (widgetExpandedOverlay && !widgetExpandedClosing) {
    for (uint8_t i = 0; i < widgetExpandedInstanceCount; i++) {
      const WidgetInstance &instance = widgetExpandedInstances[i];
      if (instance.kind == WIDGET_NOWPLAYING && instance.nowPlayingUi &&
          instance.nowPlayingUi->setup == setup) return true;
    }
  }
  for (uint8_t i = 0; i < widgetInstanceCount; i++) {
    const WidgetInstance &instance = widgetInstances[i];
    if (instance.kind == WIDGET_NOWPLAYING && instance.nowPlayingUi && instance.card &&
        lv_obj_is_valid(instance.card) && instance.nowPlayingUi->setup == setup &&
        instance.nowPlayingUi->layout == NP_LAYOUT_FULL &&
        instance.nowPlayingUi->hasVolume) return true;
  }
  return false;
}

/* Whether named widget `index` is on screen, on the page or opened. */
bool nowPlayingSetupOnScreen(uint8_t index) {
  if (widgetExpandedOverlay && !widgetExpandedClosing) {
    for (uint8_t i = 0; i < widgetExpandedInstanceCount; i++) {
      const WidgetInstance &instance = widgetExpandedInstances[i];
      if (instance.kind == WIDGET_NOWPLAYING && instance.nowPlayingUi &&
          instance.nowPlayingUi->setup == index) return true;
    }
  }
  for (uint8_t i = 0; i < widgetInstanceCount; i++) {
    const WidgetInstance &instance = widgetInstances[i];
    if (instance.kind == WIDGET_NOWPLAYING && instance.nowPlayingUi && instance.card &&
        lv_obj_is_valid(instance.card) && instance.nowPlayingUi->setup == index) return true;
  }
  return false;
}

bool nowPlayingOnScreen() {
  if (nowPlayingExpandedOpen()) return true;
  for (uint8_t i = 0; i < widgetInstanceCount; i++) {
    const WidgetInstance &instance = widgetInstances[i];
    if (instance.kind == WIDGET_NOWPLAYING && instance.card && lv_obj_is_valid(instance.card)) {
      return true;
    }
  }
  return false;
}

static void npRefreshAll() {
  for (uint8_t i = 0; i < widgetInstanceCount; i++) {
    WidgetInstance &instance = widgetInstances[i];
    if (instance.kind == WIDGET_NOWPLAYING && instance.card && lv_obj_is_valid(instance.card)) {
      refreshNowPlayingUi(instance.nowPlayingUi);
    }
  }
  if (widgetExpandedOverlay && !widgetExpandedClosing) {
    for (uint8_t i = 0; i < widgetExpandedInstanceCount; i++) {
      WidgetInstance &instance = widgetExpandedInstances[i];
      if (instance.kind == WIDGET_NOWPLAYING) refreshNowPlayingUi(instance.nowPlayingUi);
    }
  }
  npRefreshPopup();
}

/* From the loop: button presses, artwork, the pop-up timer and repaints. */
void serviceNowPlaying(uint32_t now) {
  uint8_t action = npPendingAction;
  if (action != NP_ACT_NONE) {
    uint8_t index = npPendingIndex;
    npPendingAction = NP_ACT_NONE;
    if (npUse(npPendingSetup)) runNowPlayingAction(action, index);
  }
  npFetchCollect();
  if (npPopup && npPopupUntilMs && (int32_t)(now - npPopupUntilMs) >= 0) npHideVolumePopup();
  if (displaySleeping) {
    if (npPopup) npHideVolumePopup();
    return;
  }
  npServiceLocalSources(now);
  serviceNowPlayingArtwork(now);
  if (npDirty) {
    npDirty = false;
    npRefreshAll();
  }
}

static uint8_t npSourceFromName(const char *name) {
  if (!name) return NP_SRC_NONE;
  if (!strcmp(name, "homeassistant")) return NP_SRC_HA;
  if (!strcmp(name, "mqtt")) return NP_SRC_MQTT;
  if (!strcmp(name, "homebridge")) return NP_SRC_HOMEBRIDGE;
  if (!strcmp(name, "chromecast")) return NP_SRC_CAST;
  return NP_SRC_NONE;
}

static const char *npSourceName(uint8_t type) {
  switch (type) {
    case NP_SRC_HA: return "Home Assistant";
    case NP_SRC_MQTT: return "MQTT";
    case NP_SRC_HOMEBRIDGE: return "Homebridge";
    case NP_SRC_CAST: return "Chromecast";
    default: return "none";
  }
}

/*
  One half: {device, source, entity, accessory, name,
             mqtt:{jsonTopic, fields:{state,...}, volumeScale},
             keys:{device, volumeUp, ..., inputs:[...]}}
  WebConfig works the source out from the device chosen and writes it here,
  so the remote never has to guess what kind of device it is.
*/
static void npLoadHalf(NpSourceSettings &half, JsonObjectConst raw, const char *legacyEntity) {
  memset(&half, 0, sizeof(half));
  if (raw.isNull()) {
    half.type = legacyEntity && legacyEntity[0] ? NP_SRC_HA : NP_SRC_NONE;
    strlcpy(half.entity, legacyEntity ? legacyEntity : "", sizeof(half.entity));
    return;
  }
  half.type = npSourceFromName(raw["source"] | "none");
  strlcpy(half.device, raw["device"] | "", sizeof(half.device));
  strlcpy(half.entity, raw["entity"] | "", sizeof(half.entity));
  strlcpy(half.accessory, raw["accessory"] | "", sizeof(half.accessory));
  copyDisplayTextAscii(raw["name"] | "", half.name, sizeof(half.name));
  JsonObjectConst mqtt = raw["mqtt"].as<JsonObjectConst>();
  strlcpy(half.mqttJsonTopic, mqtt["jsonTopic"] | "", sizeof(half.mqttJsonTopic));
  JsonObjectConst fields = mqtt["fields"].as<JsonObjectConst>();
  for (uint8_t f = 0; f < NPF_COUNT; f++) {
    strlcpy(half.mqttFields[f], fields[NP_MQTT_FIELD_KEYS[f]] | "", sizeof(half.mqttFields[f]));
  }
  const char *scale = mqtt["volumeScale"] | "unit";
  half.volumeScale = !strcmp(scale, "percent") ? NP_SCALE_PERCENT
                   : !strcmp(scale, "db") ? NP_SCALE_DB : NP_SCALE_UNIT;
  JsonObjectConst keys = raw["keys"].as<JsonObjectConst>();
  strlcpy(half.keysDevice, keys["device"] | "", sizeof(half.keysDevice));
  for (uint8_t k = 0; k < NPK_COUNT; k++) {
    strlcpy(half.keys[k], keys[NP_KEY_NAMES[k]] | "", sizeof(half.keys[k]));
  }
  for (JsonVariantConst input : keys["inputs"].as<JsonArrayConst>()) {
    if (half.inputCount >= NP_MAX_LIST) break;
    const char *id = input | "";
    if (id[0]) strlcpy(half.inputs[half.inputCount++], id, sizeof(half.inputs[0]));
  }
}

static bool npHalfSameSource(const NpSourceSettings &a, const NpSourceSettings &b) {
  return a.type == b.type && !strcmp(a.entity, b.entity) && !strcmp(a.accessory, b.accessory) &&
         !strcmp(a.mqttJsonTopic, b.mqttJsonTopic) && !strcmp(a.keysDevice, b.keysDevice);
}

static bool npSetupSameSources(const NpSetup &a, const NpSetup &b) {
  if (a.mediaCount != b.mediaCount || !npHalfSameSource(a.volume, b.volume)) return false;
  for (uint8_t m = 0; m < a.mediaCount; m++) {
    if (!npHalfSameSource(a.media[m], b.media[m])) return false;
  }
  return true;
}

static bool npSetupUsesMqtt(const NpSetup &setup) {
  if (setup.volume.type == NP_SRC_MQTT) return true;
  for (uint8_t m = 0; m < setup.mediaCount; m++) if (setup.media[m].type == NP_SRC_MQTT) return true;
  return false;
}

/* One named widget from its JSON: {id, name, media:[half, ...], volume:half,
   hideAudioLabel, allowInput, ...}. */
static void npLoadSetup(NpSetup &setup, JsonObjectConst raw, uint8_t index) {
  npDefaultSetup(setup);
  const char *id = raw["id"] | "";
  if (id[0]) strlcpy(setup.id, id, sizeof(setup.id));
  else snprintf(setup.id, sizeof(setup.id), "np%u", (unsigned)(index + 1));
  copyDisplayTextAscii(raw["name"] | "Now Playing", setup.name, sizeof(setup.name));
  JsonVariantConst media = raw["media"];
  if (media.is<JsonArrayConst>()) {
    for (JsonObjectConst half : media.as<JsonArrayConst>()) {
      if (setup.mediaCount >= NP_MAX_MEDIA) break;
      npLoadHalf(setup.media[setup.mediaCount], half, nullptr);
      if (npHalfActive(setup.media[setup.mediaCount])) setup.mediaCount++;
    }
  } else {
    // Builds before named widgets: one half, or a bare Home Assistant entity.
    npLoadHalf(setup.media[0], media.as<JsonObjectConst>(), raw["mediaEntity"] | "");
    if (npHalfActive(setup.media[0])) setup.mediaCount = 1;
  }
  npLoadHalf(setup.volume, raw["volume"].as<JsonObjectConst>(), raw["volumeEntity"] | "");
  setup.hideAudioLabel = raw["hideAudioLabel"] | false;
  setup.allowInput = raw["allowInput"] | true;
  setup.allowSoundMode = raw["allowSoundMode"] | true;
  setup.volumeDb = strcmp(raw["volumeUnit"] | "db", "percent") != 0;
  setup.dbOffset = constrain((float)(raw["dbOffset"] | -80.0f), -120.0f, 20.0f);
  setup.volumePopup = raw["volumePopup"] | true;
  setup.artwork = raw["artwork"] | true;
}

/* The named widget a page item points at, by id; the first if it names none
   or one since deleted. */
uint8_t npSetupIndexById(const char *id) {
  if (!npStorageReady() || !id || !id[0]) return 0;
  for (uint8_t i = 0; i < npSetupCount; i++) {
    if (strcmp(npSetups[i].id, id) == 0) return i;
  }
  return 0;
}

/*
  Reads widgets.nowPlaying: {setups:[...]} from this build on, or the single
  set of sources earlier builds wrote, which becomes the first named widget.
  A widget whose id and sources are unchanged keeps what it already knows.
*/
void loadNowPlayingSettings(JsonObjectConst widgets) {
  if (!npStorageReady()) return;
  JsonObjectConst settings = widgets["nowPlaying"].as<JsonObjectConst>();
  JsonArrayConst list = settings["setups"].as<JsonArrayConst>();
  uint8_t count = 1;
  if (!list.isNull()) count = constrain((int)list.size(), 1, (int)NP_MAX_SETUPS);
  NpSetup *setups = (NpSetup *)(psramFound() ? ps_calloc(count, sizeof(NpSetup))
                                             : calloc(count, sizeof(NpSetup)));
  NpRuntime *runtimes = (NpRuntime *)(psramFound() ? ps_calloc(count, sizeof(NpRuntime))
                                                   : calloc(count, sizeof(NpRuntime)));
  if (!setups || !runtimes) {
    free(setups); free(runtimes);
    Serial.println("Now Playing: no memory for the named widgets");
    return;
  }
  if (!list.isNull() && list.size()) {
    uint8_t i = 0;
    for (JsonObjectConst raw : list) {
      if (i >= count) break;
      npLoadSetup(setups[i], raw, i);
      i++;
    }
  } else if (!settings.isNull()) {
    npLoadSetup(setups[0], settings, 0);   // the earlier single widget
    strlcpy(setups[0].id, "np1", sizeof(setups[0].id));
  } else {
    npDefaultSetup(setups[0]);
    strlcpy(setups[0].id, "np1", sizeof(setups[0].id));
    strlcpy(setups[0].name, "Now Playing", sizeof(setups[0].name));
  }

  bool mqtt = false;
  for (uint8_t i = 0; i < count; i++) {
    runtimes[i].lastPlayed = 0xFF;
    if (npSetupUsesMqtt(setups[i])) mqtt = true;
    // Carry over what a widget with the same id and sources already knows.
    for (uint8_t old = 0; old < npSetupCount; old++) {
      if (strcmp(npSetups[old].id, setups[i].id) || !npSetupSameSources(npSetups[old], setups[i])) continue;
      runtimes[i] = npRuntimes[old];
      npRuntimes[old].artPixels = nullptr;   // moved, not freed below
      runtimes[i].pollNextMs = 0;
      break;
    }
  }
  for (uint8_t old = 0; old < npSetupCount; old++) {
    if (npSetupUsesMqtt(npSetups[old])) mqtt = true;
    if (npRuntimes[old].artPixels) free(npRuntimes[old].artPixels);
  }
  // Point the art descriptors at the pixels in their new home.
  for (uint8_t i = 0; i < count; i++) {
    if (runtimes[i].artPixels) runtimes[i].artDescriptor.data = runtimes[i].artPixels;
  }
  free(npSetups);
  free(npRuntimes);
  npSetups = setups;
  npRuntimes = runtimes;
  npSetupCount = count;
  npLastShownSetup = -1;
  npPopupSetupIndex = 0;
  npUse(0);
  if (mqtt) nowPlayingMqttTopicsChanged();
  for (uint8_t i = 0; i < count; i++) {
    const NpSetup &setup = setups[i];
    Serial.printf("Widgets: now playing \"%s\" (%s): %u source%s, audio %s %s%s\n",
                  setup.name, setup.id, (unsigned)setup.mediaCount, setup.mediaCount == 1 ? "" : "s",
                  npSourceName(setup.volume.type),
                  setup.volume.entity[0] ? setup.volume.entity : setup.volume.accessory,
                  setup.hideAudioLabel ? ", label hidden" : "");
  }
}
