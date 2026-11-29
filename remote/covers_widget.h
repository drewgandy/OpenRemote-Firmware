/* ---------------------------------------------------------------------- *
   Covers widget

   Roller shades, blinds and anything else that opens, stops and closes.
   Each named widget ("Deck Shades", "Kitchen") lists up to six covers and
   is placed on any number of pages.

     Size       Shows                                     Controls
     1 row      the name and how open it is               open, stop, close
     2 rows     the same, with a position slider          drag, open, stop, close
     4-5 rows   every cover, as Windows or as a List      per layout, below

   One and two rows act on all the widget's covers together. Windows draws
   the covers side by side (four at most), each dragged to a position, with
   open / stop / close for all of them underneath. List gives every cover a
   line of its own keys, with an optional "All" line. Tapping a name in
   either opens that cover alone.

   A cover is either a Home Assistant entity, which reports its position and
   movement, or another device's three commands (IR, RF, MQTT, Homebridge),
   which reports nothing: those get keys only, and a widget holding one is
   drawn as a List.

   Home Assistant covers are read through the Now Playing widget's
   background reader, one at a time, only while a covers face is on screen.

   Included from OpenRemote_1.0.ino after now_playing_widget.h.
 * ---------------------------------------------------------------------- */
#pragma once

static const uint8_t CV_MAX_SETUPS = 8;
static const uint8_t CV_MAX_COVERS = 6;
static const uint8_t CV_MAX_WINDOWS = 4;

enum CvSource : uint8_t { CV_SRC_NONE = 0, CV_SRC_HA = 1, CV_SRC_KEYS = 2 };
enum CvKey : uint8_t { CVK_OPEN, CVK_STOP, CVK_CLOSE, CVK_COUNT, CVK_POSITION = CVK_COUNT };
static const char *const CV_KEY_NAMES[CVK_COUNT] = {"open", "stop", "close"};

/* Home Assistant's cover feature bits. */
static const uint32_t CV_FEATURE_OPEN = 1;
static const uint32_t CV_FEATURE_CLOSE = 2;
static const uint32_t CV_FEATURE_POSITION = 4;
static const uint32_t CV_FEATURE_STOP = 8;

/* Read cadence: relaxed while nothing moves, quick while something does or
   just after a key press. */
static const uint32_t CV_POLL_IDLE_MS = 4000UL;
static const uint32_t CV_POLL_BUSY_MS = 1000UL;
static const uint32_t CV_POLL_FAILED_MS = 8000UL;
static const uint32_t CV_WATCH_MS = 6000UL;       // quick reads after a command
static const uint32_t CV_BATTERY_MS = 300000UL;
static const uint32_t CV_TARGET_MS = 45000UL;     // how long a target mark waits

struct CvCoverSettings {
  uint8_t type;                    // CvSource
  char entity[64];                 // Home Assistant cover
  char name[32];
  char keysDevice[48];             // a WebConfig device id, or empty
  char keys[CVK_COUNT][48];        // that device's command ids
  char battery[64];                // optional low-battery entity
};

struct CvSetup {
  char id[24];
  char name[32];
  bool windows;                    // the 4-5 row layout
  bool showAll;                    // the "All" line in the list
  CvCoverSettings covers[CV_MAX_COVERS];
  uint8_t count;
};

struct CvState {
  bool read;                       // answered at least once
  bool available;
  char state[16];                  // open, closed, opening, closing, ...
  int8_t position;                 // 0 closed .. 100 open; -1 not reported
  uint32_t supported;
  uint32_t dueAtMs;                // next read; 0 now
  uint32_t watchUntilMs;
  int8_t target;                   // requested position, -1 none
  uint32_t targetUntilMs;
  bool batteryLow;
  uint32_t batteryDueAtMs;         // 0 now
};

struct CvRuntime { CvState covers[CV_MAX_COVERS]; };

/* In PSRAM, like the Now Playing widgets. */
CvSetup *cvSetups = nullptr;
CvRuntime *cvRuntimes = nullptr;
uint8_t cvSetupCount = 0;
bool cvDirty = false;

static bool cvStorageReady() {
  if (cvSetups && cvRuntimes && cvSetupCount) return true;
  cvSetups = (CvSetup *)(psramFound() ? ps_calloc(1, sizeof(CvSetup)) : calloc(1, sizeof(CvSetup)));
  cvRuntimes = (CvRuntime *)(psramFound() ? ps_calloc(1, sizeof(CvRuntime))
                                          : calloc(1, sizeof(CvRuntime)));
  if (!cvSetups || !cvRuntimes) {
    free(cvSetups); free(cvRuntimes);
    cvSetups = nullptr; cvRuntimes = nullptr; cvSetupCount = 0;
    return false;
  }
  strlcpy(cvSetups[0].id, "cv1", sizeof(cvSetups[0].id));
  strlcpy(cvSetups[0].name, "Covers", sizeof(cvSetups[0].name));
  cvSetups[0].windows = true;
  cvSetups[0].showAll = true;
  cvRuntimes[0].covers[0].position = -1;
  cvRuntimes[0].covers[0].target = -1;
  cvSetupCount = 1;
  return true;
}

/* ------------------------------------------------------------ state */

/* What one control acts on: a single cover, or (target -1) all of them. */
struct CvSummary {
  uint8_t count;          // covers included
  bool anyHa;             // at least one reports state
  bool read;              // every Home Assistant one has answered
  bool unavailable;       // every Home Assistant one is unavailable
  bool opening, closing;
  bool mixed;             // positions or states differ
  bool positional;        // a position can be set on at least one
  int16_t position;       // average of those reported, -1 none
  int8_t target;          // the requested position, if all share one
  bool canOpen, canStop, canClose;
  bool batteryLow;
};

static bool cvHasMappedKey(const CvCoverSettings &cover, uint8_t key) {
  return key < CVK_COUNT && cover.keysDevice[0] && cover.keys[key][0];
}

/* Whether a key can do anything for this cover. Before the first answer a
   Home Assistant cover is assumed able, so a quick press is not lost. */
static bool cvCan(const CvCoverSettings &cover, const CvState &s, uint8_t key) {
  if (cvHasMappedKey(cover, key)) return true;
  if (cover.type != CV_SRC_HA || !cover.entity[0]) return false;
  if (!s.read) return key != CVK_POSITION;
  if (!s.available) return false;
  switch (key) {
    case CVK_OPEN: return (s.supported & CV_FEATURE_OPEN) != 0;
    case CVK_STOP: return (s.supported & CV_FEATURE_STOP) != 0;
    case CVK_CLOSE: return (s.supported & CV_FEATURE_CLOSE) != 0;
    case CVK_POSITION: return (s.supported & CV_FEATURE_POSITION) != 0 && s.position >= 0;
    default: return false;
  }
}

static CvSummary cvSummarise(uint8_t setup, int8_t target) {
  CvSummary sum = {};
  sum.position = -1;
  sum.target = -1;
  sum.read = true;
  if (setup >= cvSetupCount) return sum;
  const CvSetup &config = cvSetups[setup];
  int total = 0, positions = 0, low = 101, high = -1, haCount = 0, gone = 0;
  const char *firstState = nullptr;
  bool targetsAgree = true;
  int firstTarget = -2;
  for (uint8_t i = 0; i < config.count; i++) {
    if (target >= 0 && i != (uint8_t)target) continue;
    const CvCoverSettings &cover = config.covers[i];
    const CvState &s = cvRuntimes[setup].covers[i];
    sum.count++;
    sum.canOpen |= cvCan(cover, s, CVK_OPEN);
    sum.canStop |= cvCan(cover, s, CVK_STOP);
    sum.canClose |= cvCan(cover, s, CVK_CLOSE);
    sum.positional |= cvCan(cover, s, CVK_POSITION);
    if (s.batteryLow) sum.batteryLow = true;
    if (cover.type != CV_SRC_HA) continue;
    haCount++;
    sum.anyHa = true;
    if (!s.read) { sum.read = false; continue; }
    if (!s.available) { gone++; continue; }
    if (!strcmp(s.state, "opening")) sum.opening = true;
    else if (!strcmp(s.state, "closing")) sum.closing = true;
    if (!firstState) firstState = s.state;
    else if (strcmp(firstState, s.state)) sum.mixed = true;
    if (s.position >= 0) {
      total += s.position;
      positions++;
      if (s.position < low) low = s.position;
      if (s.position > high) high = s.position;
    }
    if (firstTarget == -2) firstTarget = s.target;
    else if (firstTarget != s.target) targetsAgree = false;
  }
  if (positions) {
    sum.position = (int16_t)((total + positions / 2) / positions);
    // Positions decide, when there are any: 99 and 100 are both "Open".
    sum.mixed = high - low > 3;
  }
  sum.unavailable = haCount && gone == haCount;
  if (targetsAgree && firstTarget >= 0) sum.target = (int8_t)firstTarget;
  return sum;
}

/* "Open", "Closed", "60% open" ("60%" where space is short), "Closing"... */
static void cvStateText(const CvSummary &sum, uint8_t setup, int8_t target, bool narrow,
                        char *out, size_t size) {
  out[0] = '\0';
  if (!sum.anyHa) return;
  if (sum.unavailable) { strlcpy(out, narrow ? "Offline" : "Unavailable", size); return; }
  if (sum.opening || sum.closing) {
    if (sum.opening && sum.closing) strlcpy(out, "Moving", size);
    else strlcpy(out, sum.opening ? "Opening" : "Closing", size);
    if (!narrow && sum.position >= 0 && !sum.mixed) {
      size_t used = strlen(out);
      snprintf(out + used, size - used, " %d%%", sum.position);
    }
    return;
  }
  if (!sum.read) { strlcpy(out, "--", size); return; }
  if (sum.mixed) { strlcpy(out, "Mixed", size); return; }
  if (sum.position >= 98) { strlcpy(out, "Open", size); return; }
  if (sum.position >= 0 && sum.position <= 2) { strlcpy(out, "Closed", size); return; }
  if (sum.position >= 0) {
    snprintf(out, size, narrow ? "%d%%" : "%d%% open", sum.position);
    return;
  }
  // No position: whatever the entity calls itself.
  for (uint8_t i = 0; i < cvSetups[setup].count; i++) {
    if (target >= 0 && i != (uint8_t)target) continue;
    const CvState &s = cvRuntimes[setup].covers[i];
    if (!s.read || !s.available) continue;
    strlcpy(out, s.state, size);
    if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 'a' + 'A');
    return;
  }
}

/* ------------------------------------------------------------ reads */

/* Fills a state from a Home Assistant /api/states answer. */
static void cvApplyCover(CvState &s, int status, const String &response) {
  CvState next = s;
  uint32_t now = millis();
  if (status == 404) {
    next.read = true;
    next.available = false;
    strlcpy(next.state, "unavailable", sizeof(next.state));
    next.position = -1;
    next.dueAtMs = now + CV_POLL_FAILED_MS;
  } else {
    JsonDocument filter;
    filter["state"] = true;
    filter["attributes"]["current_position"] = true;
    filter["attributes"]["supported_features"] = true;
    JsonDocument doc(&psramJsonAllocator);
    if (status < 200 || status >= 300 ||
        deserializeJson(doc, response, DeserializationOption::Filter(filter))) {
      s.dueAtMs = now + CV_POLL_FAILED_MS;
      return;
    }
    next.read = true;
    strlcpy(next.state, doc["state"] | "unknown", sizeof(next.state));
    next.available = strcmp(next.state, "unavailable") && strcmp(next.state, "unknown");
    JsonVariantConst position = doc["attributes"]["current_position"];
    next.position = position.isNull() ? -1 : (int8_t)constrain((int)(position.as<float>() + 0.5f), 0, 100);
    next.supported = doc["attributes"]["supported_features"] | 0;
    bool moving = !strcmp(next.state, "opening") || !strcmp(next.state, "closing");
    // The mark goes once the cover is there, or has had its time.
    if (next.target >= 0 &&
        ((next.position >= 0 && abs((int)next.position - (int)next.target) <= 2 && !moving) ||
         (int32_t)(now - next.targetUntilMs) >= 0)) {
      next.target = -1;
    }
    bool watching = next.watchUntilMs && (int32_t)(now - next.watchUntilMs) < 0;
    if (!watching) next.watchUntilMs = 0;
    next.dueAtMs = now + (moving || watching ? CV_POLL_BUSY_MS : CV_POLL_IDLE_MS);
  }
  if (!next.dueAtMs) next.dueAtMs = 1;
  if (next.read != s.read || next.available != s.available || next.position != s.position ||
      next.supported != s.supported || next.target != s.target || strcmp(next.state, s.state)) {
    cvDirty = true;
  }
  s = next;
}

/* A binary battery sensor is on when low; a level sensor is low at 20% or less. */
static void cvApplyBattery(CvState &s, const char *entity, int status, const String &response) {
  uint32_t now = millis();
  s.batteryDueAtMs = now + CV_BATTERY_MS;
  if (!s.batteryDueAtMs) s.batteryDueAtMs = 1;
  if (status < 200 || status >= 300) return;
  JsonDocument filter;
  filter["state"] = true;
  JsonDocument doc(&psramJsonAllocator);
  if (deserializeJson(doc, response, DeserializationOption::Filter(filter))) return;
  const char *state = doc["state"] | "";
  bool low = false;
  if (!strncmp(entity, "binary_sensor.", 14)) {
    low = !strcmp(state, "on");
  } else {
    char *end = nullptr;
    float level = strtof(state, &end);
    low = end != state && level <= 20.0f;
  }
  if (low != s.batteryLow) {
    s.batteryLow = low;
    cvDirty = true;
  }
}

/* Called by the background reader with every answer, whoever asked for it. */
void coversHaResult(const char *entity, int status, const String &response, const String &error) {
  if (!entity || !entity[0] || !cvSetups) return;
  bool logged = false;
  for (uint8_t n = 0; n < cvSetupCount; n++) {
    for (uint8_t i = 0; i < cvSetups[n].count; i++) {
      const CvCoverSettings &cover = cvSetups[n].covers[i];
      CvState &s = cvRuntimes[n].covers[i];
      if (cover.type == CV_SRC_HA && !strcmp(cover.entity, entity)) {
        if (!logged && (status < 200 || status >= 300)) {
          Serial.printf("Covers: could not read %s - %s\n", entity, error.c_str());
          logged = true;
        }
        cvApplyCover(s, status, response);
      }
      if (cover.battery[0] && !strcmp(cover.battery, entity)) {
        cvApplyBattery(s, entity, status, response);
      }
    }
  }
}

bool coversSetupOnScreen(uint8_t index);
/* With the other widgets, further down the sketch. */
void openWidgetFullScreen(lv_obj_t *sourceTile, uint8_t kind, uint8_t custom);

static bool cvAnyHa(const CvSetup &setup) {
  for (uint8_t i = 0; i < setup.count; i++) {
    if (setup.covers[i].type == CV_SRC_HA && setup.covers[i].entity[0]) return true;
    if (setup.covers[i].battery[0]) return true;
  }
  return false;
}

/* Whether anything on screen needs reading over the network. */
bool coversPollWanted() {
  if (displaySleeping || !cvSetups || !homeAssistantConfigured()) return false;
  for (uint8_t n = 0; n < cvSetupCount; n++) {
    if (cvAnyHa(cvSetups[n]) && coversSetupOnScreen(n)) return true;
  }
  return false;
}

/* Starts the most overdue read among the covers on screen, if the reader is
   free. The caller has the station connected. */
void pollCovers(uint32_t now) {
  if (!cvSetups || displaySleeping || !homeAssistantConfigured() || npFetchBusy()) return;
  const char *entity = nullptr;
  CvState *state = nullptr;
  bool battery = false;
  int32_t best = -1;
  for (uint8_t n = 0; n < cvSetupCount; n++) {
    if (!coversSetupOnScreen(n)) continue;
    for (uint8_t i = 0; i < cvSetups[n].count; i++) {
      const CvCoverSettings &cover = cvSetups[n].covers[i];
      CvState &s = cvRuntimes[n].covers[i];
      if (cover.type == CV_SRC_HA && cover.entity[0]) {
        // Never read comes first.
        int32_t overdue = s.dueAtMs ? (int32_t)(now - s.dueAtMs) : INT32_MAX;
        if (overdue >= 0 && overdue > best) {
          best = overdue; entity = cover.entity; state = &s; battery = false;
        }
      }
      if (cover.battery[0]) {
        // A battery can wait for every cover.
        int32_t overdue = s.batteryDueAtMs ? (int32_t)(now - s.batteryDueAtMs) : 0;
        if (overdue >= 0 && best < 0) {
          entity = cover.battery; state = &s; battery = true;
          best = 0;
        }
      }
    }
  }
  if (!entity) return;
  // Held off until the answer lands, so a slow one is not asked for twice.
  if (battery) state->batteryDueAtMs = now + CV_POLL_FAILED_MS;
  else state->dueAtMs = now + CV_POLL_FAILED_MS;
  if (!npFetchTaskFailed) {
    npFetchStart(entity);
    if (!npFetchTaskFailed) return;
  }
  // No background task: read on the loop.
  String response, error;
  int status = homeAssistantRequest("GET", String("/api/states/") + entity, "", response, error);
  coversHaResult(entity, status, response, error);
}

/* Reads this cover soon, and keeps reading quickly for a few seconds. */
static void cvWatch(CvState &s) {
  uint32_t now = millis();
  s.watchUntilMs = now + CV_WATCH_MS;
  s.dueAtMs = now + 400UL;
}

/* Every command the remote sends passes here, so a cover moved by a page
   button or a hardware key is read back as promptly as one moved here. */
void coversNoteCommand(const DeviceCommand &command, bool sent) {
  if (!sent || !cvSetups || command.kind != DeviceCommand::HOMEASSISTANT) return;
  if (!command.haEntityId || strncmp(command.haEntityId, "cover.", 6)) return;
  for (uint8_t n = 0; n < cvSetupCount; n++) {
    for (uint8_t i = 0; i < cvSetups[n].count; i++) {
      const CvCoverSettings &cover = cvSetups[n].covers[i];
      if (cover.type != CV_SRC_HA || !cover.entity[0]) continue;
      // The entity itself, or one of a comma-separated list.
      size_t length = strlen(cover.entity);
      for (const char *at = command.haEntityId; (at = strstr(at, cover.entity)); at += length) {
        if ((at == command.haEntityId || at[-1] == ',') && (at[length] == ',' || !at[length])) {
          cvWatch(cvRuntimes[n].covers[i]);
          break;
        }
      }
    }
  }
}

/* ------------------------------------------------------------ commands */

static const char *cvService(uint8_t key) {
  switch (key) {
    case CVK_OPEN: return "cover.open_cover";
    case CVK_STOP: return "cover.stop_cover";
    case CVK_CLOSE: return "cover.close_cover";
    default: return "cover.set_cover_position";
  }
}

static bool cvCallHa(const char *entities, uint8_t key, int position) {
  DeviceCommand command;
  memset(&command, 0, sizeof(command));
  command.kind = DeviceCommand::HOMEASSISTANT;
  command.haEntityId = const_cast<char *>(entities);
  command.haService = const_cast<char *>(cvService(key));
  command.haDataKey = const_cast<char *>(key == CVK_POSITION ? "position" : "");
  command.haDataText = const_cast<char *>("");
  command.haDataKind = key == CVK_POSITION ? HA_DATA_NUMBER : HA_DATA_NONE;
  command.haDataValue = (float)position;
  command.haHasData = key == CVK_POSITION;
  command.haShowState = false;
  return transmitIrCommand(command);
}

/* Marks where a cover has been asked to go, or clears the mark. */
static void cvNoteSent(CvState &s, uint8_t key, int position) {
  if (key == CVK_POSITION) {
    s.target = (int8_t)position;
    s.targetUntilMs = millis() + CV_TARGET_MS;
  } else {
    s.target = -1;
  }
  cvWatch(s);
}

/*
  Sends one key to a cover, or to all of a widget's. Home Assistant covers
  going directly share one call, so they start together; a dock relays one
  entity at a time.
*/
static void cvSend(uint8_t setup, int8_t target, uint8_t key, int position) {
  if (setup >= cvSetupCount) return;
  CvSetup &config = cvSetups[setup];
  static char joined[CV_MAX_COVERS * 64];
  uint8_t grouped[CV_MAX_COVERS];
  uint8_t groupedCount = 0;
  joined[0] = '\0';
  bool oneByOne = homeAssistantShouldUseDock();
  for (uint8_t i = 0; i < config.count; i++) {
    if (target >= 0 && i != (uint8_t)target) continue;
    const CvCoverSettings &cover = config.covers[i];
    CvState &s = cvRuntimes[setup].covers[i];
    if (!cvCan(cover, s, key)) continue;
    if (cvHasMappedKey(cover, key)) {
      DeviceCommand *command = npFindCommand(npFindDevice(cover.keysDevice), cover.keys[key]);
      if (!command) {
        Serial.printf("Covers: %s key of %s is mapped to a missing command\n",
                      CV_KEY_NAMES[key], cover.name);
        continue;
      }
      if (transmitRuntimeCommand(command) != RUNTIME_COMMAND_FAILED) cvNoteSent(s, key, position);
      continue;
    }
    if (oneByOne) {
      if (cvCallHa(cover.entity, key, position)) cvNoteSent(s, key, position);
      continue;
    }
    if (joined[0]) strlcat(joined, ",", sizeof(joined));
    strlcat(joined, cover.entity, sizeof(joined));
    grouped[groupedCount++] = i;
  }
  if (groupedCount && cvCallHa(joined, key, position)) {
    for (uint8_t g = 0; g < groupedCount; g++) {
      cvNoteSent(cvRuntimes[setup].covers[grouped[g]], key, position);
    }
  }
  cvDirty = true;
}

/* ------------------------------------------------------------ faces */

enum CvFace : uint8_t {
  CV_FACE_SLIM = 0,    // 1 row
  CV_FACE_TWO,         // 2 rows
  CV_FACE_WINDOWS,     // 4-5 rows, or one cover opened
  CV_FACE_LIST,        // 4-5 rows
  CV_FACE_BUTTONS      // one cover without a position, opened
};

/* One cover, or "All", as drawn. */
struct CvItemUi {
  int8_t target;               // cover index, or -1 for all
  bool narrow;
  lv_obj_t *nameZone;          // tap to open this cover alone
  lv_obj_t *state;
  lv_obj_t *battery;
  lv_obj_t *keys[CVK_COUNT];
  // The draggable position: a window (fabric from the top) or a bar.
  lv_obj_t *drag;
  lv_obj_t *fill;
  lv_obj_t *hem;
  lv_obj_t *mark;
  int16_t trackLength;         // inner height of a window, width of a bar
};

struct CoversUi {
  uint8_t setup;
  uint8_t face;                // CvFace
  bool expanded;
  int8_t only;                 // opened on one cover, or -1
  int16_t width, height;
  lv_obj_t *card;
  lv_obj_t *root;              // everything the face draws
  lv_obj_t *allKeys[CVK_COUNT];  // under the windows
  CvItemUi items[CV_MAX_COVERS + 1];
  uint8_t itemCount;
  // The drag in progress.
  int8_t dragItem;             // -1 none
  uint8_t dragMode;            // 0 undecided, 1 dragging, 2 given up
  lv_point_t dragFrom;
  int16_t dragValue;
};

enum CvAction : uint8_t { CV_ACT_NONE = 0, CV_ACT_SEND, CV_ACT_OPEN_ONE };
struct CvPending {
  volatile uint8_t action;
  uint8_t setup;
  int8_t target;
  uint8_t key;
  uint8_t position;
  lv_obj_t *card;
  bool expanded;
};
CvPending cvPending = {};
int8_t cvOpenOnly = -1;      // read by the face the expanded view builds next

static lv_color_t cvWarning() { return lvRgb(255, 159, 10); }
static lv_color_t cvFabric() { return lvRgb(201, 190, 168); }
static lv_color_t cvGlass() { return lvRgb(88, 138, 188); }

/* A key finds its item by identity, so one handler serves every face. */
static void cvKeyEvent(lv_event_t *event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
  CoversUi *ui = (CoversUi *)lv_event_get_user_data(event);
  lv_obj_t *key = lv_event_get_target(event);
  lastWakeMs = millis();
  if (!ui) return;
  for (uint8_t k = 0; k < CVK_COUNT; k++) {
    if (key == ui->allKeys[k]) {
      cvPending.setup = ui->setup;
      cvPending.target = ui->only;
      cvPending.key = k;
      cvPending.position = 0;
      cvPending.action = CV_ACT_SEND;
      return;
    }
  }
  for (uint8_t i = 0; i < ui->itemCount; i++) {
    CvItemUi &item = ui->items[i];
    if (key == item.nameZone) {
      cvPending.setup = ui->setup;
      cvPending.target = item.target;
      cvPending.card = ui->card;
      cvPending.expanded = ui->expanded;
      cvPending.action = CV_ACT_OPEN_ONE;
      return;
    }
    for (uint8_t k = 0; k < CVK_COUNT; k++) {
      if (key != item.keys[k]) continue;
      cvPending.setup = ui->setup;
      cvPending.target = item.target;
      cvPending.key = k;
      cvPending.position = 0;
      cvPending.action = CV_ACT_SEND;
      return;
    }
  }
}

/* Only on a change: LVGL redraws whatever is set, even to the same value, and
   faces are refreshed on a timer. */
static void cvSetShown(lv_obj_t *obj, bool shown) {
  if (!obj || lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN) != shown) return;
  if (shown) lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static void cvSetBgOpa(lv_obj_t *obj, lv_opa_t opacity) {
  if (lv_obj_get_style_bg_opa(obj, LV_PART_MAIN) != opacity) {
    lv_obj_set_style_bg_opa(obj, opacity, 0);
  }
}

/* Draws a window's fabric, or a bar's fill, at `position` (100 open). */
static void cvDrawPosition(const CoversUi *ui, const CvItemUi &item, int position) {
  if (!item.drag) return;
  bool window = ui->face == CV_FACE_WINDOWS;
  // With no position to show, the window dims rather than looking open.
  if (window) cvSetBgOpa(lv_obj_get_child(item.drag, 0), position < 0 ? LV_OPA_20 : LV_OPA_60);
  if (position < 0) {
    cvSetShown(item.fill, false);
    cvSetShown(item.hem, false);
    return;
  }
  if (window) {
    // 100 leaves just the rolled-up edge showing.
    int drop = ((100 - position) * item.trackLength + 50) / 100;
    if (drop > 0) lv_obj_set_height(item.fill, drop);
    cvSetShown(item.fill, drop > 0);
    cvSetShown(item.hem, true);
    lv_obj_set_y(item.hem, 2 + (drop > 3 ? drop - 3 : 0));
  } else {
    int length = (position * item.trackLength + 50) / 100;
    if (length > 0) lv_obj_set_width(item.fill, length);
    cvSetShown(item.fill, length > 0);
    cvSetShown(item.hem, true);
    // The handle is 14px on an area 14px longer than the track.
    lv_obj_set_x(item.hem, constrain(length, 0, (int)item.trackLength));
  }
}

static void cvEnableKey(lv_obj_t *key, bool enabled) {
  if (!key) return;
  lv_opa_t opacity = enabled ? LV_OPA_COVER : LV_OPA_30;
  lv_obj_t *label = lv_obj_get_child(key, 0);
  if (label && lv_obj_get_style_text_opa(label, LV_PART_MAIN) != opacity) {
    lv_obj_set_style_text_opa(label, opacity, 0);
  }
  cvSetBgOpa(key, enabled ? LV_OPA_80 : LV_OPA_30);
}

static void cvRefreshItem(CoversUi *ui, uint8_t index) {
  CvItemUi &item = ui->items[index];
  CvSummary sum = cvSummarise(ui->setup, item.target);
  bool dragging = ui->dragItem == (int8_t)index && ui->dragMode == 1;
  if (item.state) {
    char text[32];
    if (dragging) snprintf(text, sizeof(text), item.narrow ? "%d%%" : "%d%% open", ui->dragValue);
    else cvStateText(sum, ui->setup, item.target, item.narrow, text, sizeof(text));
    setWidgetLabelText(item.state, text);
  }
  cvSetShown(item.battery, sum.batteryLow);
  for (uint8_t k = 0; k < CVK_COUNT; k++) {
    cvEnableKey(item.keys[k], k == CVK_OPEN ? sum.canOpen : k == CVK_STOP ? sum.canStop : sum.canClose);
  }
  if (!item.drag) return;
  int position = sum.unavailable ? -1 : sum.position;
  cvDrawPosition(ui, item, dragging ? ui->dragValue : position);
  // A thin mark where it is headed, until it gets there.
  if (!dragging && sum.target >= 0 && position >= 0) {
    cvSetShown(item.mark, true);
    if (ui->face == CV_FACE_WINDOWS) {
      int drop = ((100 - sum.target) * item.trackLength + 50) / 100;
      lv_obj_set_y(item.mark, 2 + constrain(drop - 1, 0, item.trackLength - 2));
    } else {
      int length = (sum.target * item.trackLength + 50) / 100;
      lv_obj_set_x(item.mark, constrain(length - 1, 0, item.trackLength - 2));
    }
  } else {
    cvSetShown(item.mark, false);
  }
}

void refreshCoversUi(CoversUi *ui) {
  if (!ui || !ui->root || ui->setup >= cvSetupCount) return;
  for (uint8_t i = 0; i < ui->itemCount; i++) cvRefreshItem(ui, i);
  if (ui->allKeys[CVK_OPEN]) {
    CvSummary sum = cvSummarise(ui->setup, ui->only);
    cvEnableKey(ui->allKeys[CVK_OPEN], sum.canOpen);
    cvEnableKey(ui->allKeys[CVK_STOP], sum.canStop);
    cvEnableKey(ui->allKeys[CVK_CLOSE], sum.canClose);
  }
}

/*
  Dragging a window or a bar. A tap does nothing: the finger has to travel
  along the track first, so a brush past never moves a shade, and a movement
  across it is left to the page (a swipe or a scroll).
*/
static void cvDragEvent(lv_event_t *event) {
  CoversUi *ui = (CoversUi *)lv_event_get_user_data(event);
  lv_event_code_t code = lv_event_get_code(event);
  if (!ui || (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING &&
              code != LV_EVENT_RELEASED && code != LV_EVENT_PRESS_LOST)) return;
  lv_obj_t *target = lv_event_get_target(event);
  int8_t index = -1;
  for (uint8_t i = 0; i < ui->itemCount; i++) {
    if (ui->items[i].drag == target) index = (int8_t)i;
  }
  if (index < 0) return;
  CvItemUi &item = ui->items[index];
  lv_indev_t *indev = lv_indev_get_act();
  lv_point_t point = {0, 0};
  if (indev) lv_indev_get_point(indev, &point);
  lastWakeMs = millis();
  if (code == LV_EVENT_PRESSED) {
    ui->dragItem = index;
    ui->dragMode = cvSummarise(ui->setup, item.target).positional ? 0 : 2;
    ui->dragFrom = point;
    return;
  }
  if (ui->dragItem != index) return;
  bool scrolled = indev && lv_indev_get_scroll_obj(indev);
  bool window = ui->face == CV_FACE_WINDOWS;
  if (code == LV_EVENT_PRESSING) {
    int along = abs(window ? point.y - ui->dragFrom.y : point.x - ui->dragFrom.x);
    int across = abs(window ? point.x - ui->dragFrom.x : point.y - ui->dragFrom.y);
    if (ui->dragMode == 0) {
      if (scrolled || (across >= 10 && across >= along)) ui->dragMode = 2;
      else if (along >= 8 && along > across) ui->dragMode = 1;
    }
    if (ui->dragMode != 1) return;
    lv_area_t area;
    lv_obj_get_coords(item.drag, &area);
    // A bar is inset 7px inside its touch area, a window 3px.
    int offset = window ? point.y - (area.y1 + 3) : point.x - (area.x1 + 7);
    int share = (constrain(offset, 0, (int)item.trackLength) * 100 + item.trackLength / 2) /
                item.trackLength;
    int value = window ? 100 - share : share;
    // The ends are hard to hit exactly.
    if (value >= 97) value = 100;
    if (value <= 3) value = 0;
    ui->dragValue = (int16_t)value;
    cvRefreshItem(ui, (uint8_t)index);
    return;
  }
  bool send = code == LV_EVENT_RELEASED && ui->dragMode == 1 && !scrolled;
  if (send) {
    cvPending.setup = ui->setup;
    cvPending.target = item.target;
    cvPending.key = CVK_POSITION;
    cvPending.position = (uint8_t)ui->dragValue;
    cvPending.action = CV_ACT_SEND;
  }
  ui->dragItem = -1;
  ui->dragMode = 0;
  cvRefreshItem(ui, (uint8_t)index);
}

static lv_obj_t *cvKey(CoversUi *ui, int x, int y, int w, int h, const char *text) {
  lv_obj_t *key = lv_obj_create(ui->root);
  lv_obj_remove_style_all(key);
  lv_obj_set_pos(key, x, y);
  lv_obj_set_size(key, w, h);
  lv_obj_set_style_radius(key, 7, 0);
  lv_obj_set_style_bg_color(key, npKeyColour(), 0);
  lv_obj_set_style_bg_opa(key, LV_OPA_80, 0);
  lv_obj_set_style_bg_color(key, lvRgb(70, 90, 115), LV_STATE_PRESSED);
  lv_obj_add_flag(key, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(key, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_ext_click_area(key, 1);
  lv_obj_add_event_cb(key, cvKeyEvent, LV_EVENT_CLICKED, ui);
  lv_obj_t *label = makeLabel(key, text, 0, 0, &lv_font_montserrat_14, lvRgb(201, 212, 224));
  lv_obj_center(label);
  lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
  return key;
}

/* An invisible tap area over a name. */
static lv_obj_t *cvNameZone(CoversUi *ui, int x, int y, int w, int h) {
  lv_obj_t *zone = npBox(ui->root, x, y, w, h);
  lv_obj_add_flag(zone, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_radius(zone, 6, 0);
  lv_obj_set_style_bg_color(zone, lv_color_white(), LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(zone, LV_OPA_10, LV_STATE_PRESSED);
  lv_obj_add_event_cb(zone, cvKeyEvent, LV_EVENT_CLICKED, ui);
  return zone;
}

static void cvMakeDraggable(CoversUi *ui, lv_obj_t *obj, bool horizontal) {
  lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(obj, LV_OBJ_FLAG_PRESS_LOCK);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_GESTURE_BUBBLE);
  if (horizontal) {
    // Neither the page strip nor a page flick may take a sideways drag.
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_flag(obj, COVERS_SIDEWAYS_FLAG);
  } else {
    // Up and down belongs to the shade; sideways still turns the page.
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
  }
  lv_obj_add_event_cb(obj, cvDragEvent, LV_EVENT_ALL, ui);
}

/* A window: glass, the fabric hanging from the top, and its lower edge. */
static void cvBuildWindow(CoversUi *ui, CvItemUi &item, int x, int y, int w, int h) {
  lv_obj_t *frame = npBox(ui->root, x, y, w, h);
  lv_obj_set_style_radius(frame, 6, 0);
  lv_obj_set_style_bg_color(frame, lvRgb(16, 24, 36), 0);
  lv_obj_set_style_bg_opa(frame, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(frame, lv_color_white(), 0);
  lv_obj_set_style_border_opa(frame, LV_OPA_30, 0);
  lv_obj_set_style_border_width(frame, 1, 0);
  // The border insets the children by a pixel, so at 2,2 they sit 3px in.
  item.trackLength = (int16_t)(h - 6);
  lv_obj_t *glass = npBox(frame, 2, 2, w - 6, h - 6);
  lv_obj_set_style_radius(glass, 3, 0);
  lv_obj_set_style_bg_color(glass, cvGlass(), 0);
  lv_obj_set_style_bg_opa(glass, LV_OPA_60, 0);
  item.fill = npBox(frame, 2, 2, w - 6, 1);
  lv_obj_set_style_radius(item.fill, 3, 0);
  lv_obj_set_style_bg_color(item.fill, cvFabric(), 0);
  lv_obj_set_style_bg_opa(item.fill, LV_OPA_COVER, 0);
  item.hem = npBox(frame, 2, 2, w - 6, 3);
  lv_obj_set_style_bg_color(item.hem, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(item.hem, LV_OPA_COVER, 0);
  item.mark = npBox(frame, 2, 2, w - 6, 2);
  lv_obj_set_style_bg_color(item.mark, npAccent(), 0);
  lv_obj_set_style_bg_opa(item.mark, LV_OPA_COVER, 0);
  lv_obj_add_flag(item.mark, LV_OBJ_FLAG_HIDDEN);
  item.drag = frame;
  cvMakeDraggable(ui, frame, false);
}

/* A horizontal position bar with a handle, in a touch area `h` tall. */
static void cvBuildBar(CoversUi *ui, CvItemUi &item, int x, int y, int w, int h) {
  lv_obj_t *area = npBox(ui->root, x, y, w, h);
  item.trackLength = (int16_t)(w - 14);
  lv_obj_t *track = npBox(area, 7, h / 2 - 5, w - 14, 10);
  lv_obj_set_style_radius(track, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(track, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(track, LV_OPA_20, 0);
  item.fill = npBox(track, 0, 0, 1, 10);
  lv_obj_set_style_radius(item.fill, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(item.fill, npAccent(), 0);
  lv_obj_set_style_bg_opa(item.fill, LV_OPA_COVER, 0);
  item.mark = npBox(track, 0, 0, 2, 10);
  lv_obj_set_style_bg_color(item.mark, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(item.mark, LV_OPA_COVER, 0);
  lv_obj_add_flag(item.mark, LV_OBJ_FLAG_HIDDEN);
  // The handle sits on the area so it may overhang the track.
  item.hem = npBox(area, 0, h / 2 - 9, 14, 18);
  lv_obj_set_style_radius(item.hem, 5, 0);
  lv_obj_set_style_bg_color(item.hem, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(item.hem, LV_OPA_COVER, 0);
  item.drag = area;
  cvMakeDraggable(ui, area, true);
}

static lv_obj_t *cvBatteryIcon(CoversUi *ui, int x, int y) {
  lv_obj_t *icon = makeLabel(ui->root, LV_SYMBOL_BATTERY_1, x, y, &lv_font_montserrat_12,
                             cvWarning());
  lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(icon, LV_OBJ_FLAG_HIDDEN);
  return icon;
}

static const char *cvTitle(const CoversUi *ui, int8_t target) {
  const CvSetup &setup = cvSetups[ui->setup];
  if (target >= 0 && target < setup.count) return setup.covers[target].name;
  return setup.name;
}

static const char *const CV_KEY_SYMBOLS[CVK_COUNT] = {LV_SYMBOL_UP, LV_SYMBOL_STOP, LV_SYMBOL_DOWN};

/* A name on one line, a size smaller if that is what it takes to fit. */
static void cvNameLabel(CoversUi *ui, const char *text, int x, int y, int width) {
  lv_point_t size;
  lv_txt_get_size(&size, text, &lv_font_montserrat_14, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  bool small = size.x > width;
  makeWidgetLabel(ui->root, text, x, small ? y + 1 : y,
                  small ? &lv_font_montserrat_12 : &lv_font_montserrat_14, textPrimary(), width);
}

/* A name over its state, with three keys to the right, in `h` pixels. */
static void cvBuildLine(CoversUi *ui, CvItemUi &item, int y, int width, int h,
                        const char *title, bool tappable) {
  int keyW = 36, gap = 3;
  int keyX = width - 4 - (keyW * 3 + gap * 2);
  int textW = keyX - 11;
  // Covers that report nothing have no state line, so the name is centred.
  bool stateless = !cvSummarise(ui->setup, item.target).anyHa;
  int top = y + (h - (stateless ? 18 : 31)) / 2;
  cvNameLabel(ui, title, 8, top, textW);
  item.state = makeWidgetLabel(ui->root, "", 8, top + 19, &lv_font_montserrat_10,
                               widgetMutedColour(), textW - 16);
  item.battery = cvBatteryIcon(ui, keyX - 18, top + 18);
  if (tappable) item.nameZone = cvNameZone(ui, 2, y + 1, keyX - 5, h - 2);
  int keyH = min(h - 8, 40);
  for (uint8_t k = 0; k < CVK_COUNT; k++) {
    item.keys[k] = cvKey(ui, keyX + k * (keyW + gap), y + (h - keyH) / 2, keyW, keyH,
                         CV_KEY_SYMBOLS[k]);
  }
}

static void cvBuildTwoRows(CoversUi *ui, int width, int height) {
  CvItemUi &item = ui->items[0];
  item.target = -1;
  ui->itemCount = 1;
  bool stateless = !cvSummarise(ui->setup, -1).anyHa;
  cvNameLabel(ui, cvTitle(ui, -1), 10, 6, stateless ? width - 40 : width - 118);
  item.state = makeWidgetLabel(ui->root, "", width - 90, 7, &lv_font_montserrat_12,
                               widgetMutedColour(), 80, LV_TEXT_ALIGN_RIGHT);
  item.battery = cvBatteryIcon(ui, width - 108, 7);
  const CvSetup &setup = cvSetups[ui->setup];
  bool positional = false;
  for (uint8_t i = 0; i < setup.count; i++) positional |= setup.covers[i].type == CV_SRC_HA;
  // Without a position there is no slider, and the keys take the room.
  if (positional) cvBuildBar(ui, item, 5, 24, width - 10, 28);
  int keyY = positional ? 55 : 32;
  int keyW = (width - 16 - 10) / 3;
  for (uint8_t k = 0; k < CVK_COUNT; k++) {
    item.keys[k] = cvKey(ui, 8 + k * (keyW + 5), keyY, keyW, height - keyY - 6, CV_KEY_SYMBOLS[k]);
  }
}

/* Side by side: all of them, or the one that was opened. */
static void cvBuildWindows(CoversUi *ui, int top, int width, int height) {
  const CvSetup &setup = cvSetups[ui->setup];
  uint8_t count = ui->only >= 0 ? 1 : min(setup.count, CV_MAX_WINDOWS);
  int column = (width - 8) / count;
  int stateY = height - 60;
  int windowTop = top + (ui->only >= 0 ? 6 : 24);
  for (uint8_t c = 0; c < count; c++) {
    CvItemUi &item = ui->items[c];
    item.target = ui->only >= 0 ? ui->only : (int8_t)c;
    item.narrow = count > 2;
    int x = 4 + column * c;
    // Opened alone, the name is already in the header.
    if (ui->only < 0) {
      makeWidgetLabel(ui->root, setup.covers[item.target].name, x + 1, top + 5,
                      &lv_font_montserrat_12, textPrimary(), column - 2, LV_TEXT_ALIGN_CENTER);
    }
    int windowW = count == 1 ? 112 : count == 2 ? 78 : min(column - 8, 58);
    cvBuildWindow(ui, item, x + (column - windowW) / 2, windowTop, windowW, stateY - 4 - windowTop);
    item.state = makeWidgetLabel(ui->root, "", x, stateY, &lv_font_montserrat_12,
                                 widgetMutedColour(), column, LV_TEXT_ALIGN_CENTER);
    item.battery = cvBatteryIcon(ui, x + (column + windowW) / 2 - 17, windowTop + 5);
    if (ui->only < 0 && count > 1) {
      item.nameZone = cvNameZone(ui, x, top + 1, column, 22);
    }
  }
  ui->itemCount = count;
  int keyY = height - 42;
  int keyW = (width - 16 - 10) / 3;
  for (uint8_t k = 0; k < CVK_COUNT; k++) {
    char text[16];
    snprintf(text, sizeof(text), count > 1 ? "%s All" : "%s", CV_KEY_SYMBOLS[k]);
    ui->allKeys[k] = cvKey(ui, 8 + k * (keyW + 5), keyY, keyW, 36, text);
  }
}

static void cvBuildList(CoversUi *ui, int top, int width, int height) {
  const CvSetup &setup = cvSetups[ui->setup];
  bool all = setup.showAll && setup.count > 1;
  uint8_t lines = setup.count + (all ? 1 : 0);
  int room = height - top - 6;
  int lineH = min(room / max((int)lines, 1), 52);
  bool scrolls = lineH < 38;
  if (scrolls) lineH = 44;
  lv_obj_t *face = ui->root;
  lv_obj_t *list = nullptr;
  if (scrolls) {
    // More lines than fit: the list scrolls inside the widget.
    list = lv_obj_create(face);
    lv_obj_remove_style_all(list);
    lv_obj_set_pos(list, 0, top + 3);
    lv_obj_set_size(list, width, room);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_clear_flag(list, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
    lv_obj_add_flag(list, LV_OBJ_FLAG_GESTURE_BUBBLE);
    ui->root = list;
  }
  int y = scrolls ? 0 : top + 3 + (room - lineH * lines) / 2;
  for (uint8_t line = 0; line < lines; line++) {
    CvItemUi &item = ui->items[line];
    item.target = all ? (int8_t)line - 1 : (int8_t)line;
    if (line) {
      lv_obj_t *divider = glyphBar(ui->root, 8, y, width - 16, 1, 0, lv_color_white());
      lv_obj_set_style_bg_opa(divider, LV_OPA_20, 0);
    }
    cvBuildLine(ui, item, y, width, lineH, item.target < 0 ? "All" : cvTitle(ui, item.target),
                item.target >= 0);
    y += lineH;
  }
  ui->itemCount = lines;
  ui->root = face;
}

/* One cover with no position, opened: three large keys. */
static void cvBuildButtons(CoversUi *ui, int top, int width, int height) {
  CvItemUi &item = ui->items[0];
  item.target = ui->only;
  ui->itemCount = 1;
  item.state = makeWidgetLabel(ui->root, "", 8, top + 4, &lv_font_montserrat_14,
                               widgetMutedColour(), width - 16, LV_TEXT_ALIGN_CENTER);
  item.battery = cvBatteryIcon(ui, width - 28, top + 4);
  int y = top + 26;
  int keyH = (height - y - 8 - 12) / 3;
  for (uint8_t k = 0; k < CVK_COUNT; k++) {
    item.keys[k] = cvKey(ui, 24, y + k * (keyH + 6), width - 48, keyH, CV_KEY_SYMBOLS[k]);
  }
}

/* Draws, or redraws, everything inside the face's root. */
static void cvDrawFace(CoversUi *ui) {
  lv_obj_clean(ui->root);
  memset(ui->items, 0, sizeof(ui->items));
  memset(ui->allKeys, 0, sizeof(ui->allKeys));
  ui->itemCount = 0;
  ui->dragItem = -1;
  ui->dragMode = 0;
  const CvSetup &setup = cvSetups[ui->setup];
  int width = ui->width, height = ui->height;

  if (!setup.count) {
    int y = height < 70 ? 6 : height / 2 - 20;
    makeWidgetLabel(ui->root, setup.name, 0, y, &lv_font_montserrat_14, textPrimary(), width,
                    LV_TEXT_ALIGN_CENTER);
    makeWidgetLabel(ui->root, "Choose the covers in WebConfig", 0, y + 18,
                    &lv_font_montserrat_10, widgetMutedColour(), width, LV_TEXT_ALIGN_CENTER);
    return;
  }

  if (!ui->expanded && height < 70) {
    ui->face = CV_FACE_SLIM;
    CvItemUi &item = ui->items[0];
    item.target = -1;
    ui->itemCount = 1;
    // A tap on the name falls through to the tile, which opens the widget.
    cvBuildLine(ui, item, 0, width, height, cvTitle(ui, -1), false);
    return;
  }
  if (!ui->expanded && height < 160) {
    ui->face = CV_FACE_TWO;
    cvBuildTwoRows(ui, width, height);
    return;
  }

  // A single cover is always shown on its own.
  if (ui->only < 0 && setup.count == 1) ui->only = 0;
  bool keysOnly = false;
  for (uint8_t i = 0; i < setup.count; i++) {
    if (ui->only >= 0 && i != (uint8_t)ui->only) continue;
    keysOnly |= setup.covers[i].type != CV_SRC_HA;
  }

  int top = 0;
  // A single cover on a page has no header, so it gets its name here.
  if (!ui->expanded && ui->only >= 0) {
    makeWidgetLabel(ui->root, cvTitle(ui, ui->only), 8, 6, &lv_font_montserrat_14,
                    textPrimary(), width - 16, LV_TEXT_ALIGN_CENTER);
    top = 22;
  }
  if (ui->expanded) {
    // The opened view names itself and closes from its corner.
    makeWidgetLabel(ui->root, cvTitle(ui, ui->only), 30, 8, &lv_font_montserrat_14,
                    textPrimary(), width - 60, LV_TEXT_ALIGN_CENTER);
    // Not clickable, so the tap reaches the overlay, which closes.
    lv_obj_t *close = makeLabel(ui->root, LV_SYMBOL_CLOSE, width - 24, 8,
                                &lv_font_montserrat_14, widgetMutedColour());
    lv_obj_clear_flag(close, LV_OBJ_FLAG_CLICKABLE);
    top = 28;
  }

  if (ui->only >= 0) {
    if (keysOnly) {
      ui->face = CV_FACE_BUTTONS;
      cvBuildButtons(ui, top, width, height);
    } else {
      ui->face = CV_FACE_WINDOWS;
      cvBuildWindows(ui, top, width, height);
    }
  } else if (setup.windows && !keysOnly && setup.count <= CV_MAX_WINDOWS) {
    ui->face = CV_FACE_WINDOWS;
    cvBuildWindows(ui, top, width, height);
  } else {
    ui->face = CV_FACE_LIST;
    cvBuildList(ui, top, width, height);
  }
}

static void cvDeleted(lv_event_t *event) {
  CoversUi *ui = (CoversUi *)lv_event_get_user_data(event);
  if (ui) lv_mem_free(ui);
}

/* Builds the face into `parent`, which is a page tile or the expanded view. */
CoversUi *buildCoversFace(lv_obj_t *parent, int width, int height, bool expanded, uint8_t setup) {
  if (!cvStorageReady()) return nullptr;
  if (setup >= cvSetupCount) setup = 0;
  CoversUi *ui = (CoversUi *)lv_mem_alloc(sizeof(CoversUi));
  if (!ui) return nullptr;
  memset(ui, 0, sizeof(*ui));
  ui->setup = setup;
  ui->expanded = expanded;
  ui->only = expanded && cvOpenOnly < (int)cvSetups[setup].count ? cvOpenOnly : -1;
  ui->width = (int16_t)width;
  ui->height = (int16_t)height;
  ui->card = parent;
  ui->root = npBox(parent, 0, 0, width, height);
  lv_obj_add_flag(ui->root, LV_OBJ_FLAG_GESTURE_BUBBLE);
  // Freed with the root, which goes whenever the tile or the view does.
  lv_obj_add_event_cb(ui->root, cvDeleted, LV_EVENT_DELETE, ui);
  // Covers coming onto the screen are read straight away.
  for (uint8_t i = 0; i < cvSetups[setup].count; i++) cvRuntimes[setup].covers[i].dueAtMs = 0;
  cvDrawFace(ui);
  refreshCoversUi(ui);
  return ui;
}

/* ------------------------------------------------------------ service */

/* Whether named widget `index` is on screen, on the page or opened. */
bool coversSetupOnScreen(uint8_t index) {
  if (widgetExpandedOverlay && !widgetExpandedClosing) {
    // The opened view covers the page, so only it counts.
    bool coversOpen = false;
    for (uint8_t i = 0; i < widgetExpandedInstanceCount; i++) {
      const WidgetInstance &instance = widgetExpandedInstances[i];
      if (instance.kind != WIDGET_COVERS || !instance.coversUi) continue;
      coversOpen = true;
      if (instance.coversUi->setup == index) return true;
    }
    if (coversOpen) return false;
  }
  for (uint8_t i = 0; i < widgetInstanceCount; i++) {
    const WidgetInstance &instance = widgetInstances[i];
    if (instance.kind == WIDGET_COVERS && instance.coversUi && instance.card &&
        lv_obj_is_valid(instance.card) && instance.coversUi->setup == index) return true;
  }
  return false;
}

static void cvRefreshAll() {
  for (uint8_t i = 0; i < widgetInstanceCount; i++) {
    WidgetInstance &instance = widgetInstances[i];
    if (instance.kind == WIDGET_COVERS && instance.card && lv_obj_is_valid(instance.card)) {
      refreshCoversUi(instance.coversUi);
    }
  }
  if (widgetExpandedOverlay && !widgetExpandedClosing) {
    for (uint8_t i = 0; i < widgetExpandedInstanceCount; i++) {
      WidgetInstance &instance = widgetExpandedInstances[i];
      if (instance.kind == WIDGET_COVERS) refreshCoversUi(instance.coversUi);
    }
  }
}

/* Shows one cover on its own: in the view already open, or in a new one. */
static void cvOpenOne(uint8_t setup, int8_t target, lv_obj_t *card, bool expanded) {
  if (expanded) {
    for (uint8_t i = 0; i < widgetExpandedInstanceCount; i++) {
      WidgetInstance &instance = widgetExpandedInstances[i];
      if (instance.kind != WIDGET_COVERS || !instance.coversUi ||
          instance.coversUi->setup != setup) continue;
      instance.coversUi->only = target;
      cvDrawFace(instance.coversUi);
      refreshCoversUi(instance.coversUi);
    }
    return;
  }
  if (widgetExpandedOverlay || !card || !lv_obj_is_valid(card)) return;
  cvOpenOnly = target;
  openWidgetFullScreen(card, WIDGET_COVERS, setup);
  cvOpenOnly = -1;
}

/* From the loop: key presses, drags and repaints. */
void serviceCovers(uint32_t now) {
  (void)now;
  uint8_t action = cvPending.action;
  if (action != CV_ACT_NONE) {
    cvPending.action = CV_ACT_NONE;
    if (action == CV_ACT_SEND) {
      cvSend(cvPending.setup, cvPending.target, cvPending.key, cvPending.position);
    } else {
      cvOpenOne(cvPending.setup, cvPending.target, cvPending.card, cvPending.expanded);
    }
  }
  if (displaySleeping || !cvDirty) return;
  cvDirty = false;
  cvRefreshAll();
}

/* ------------------------------------------------------------ settings */

/*
  One cover: {device, source: "homeassistant"|"commands", entity, name,
              keys:{device, open, stop, close}, battery}
  WebConfig works the source out from the device chosen and writes it here.
*/
static bool cvLoadCover(CvCoverSettings &cover, JsonObjectConst raw) {
  memset(&cover, 0, sizeof(cover));
  const char *source = raw["source"] | "none";
  strlcpy(cover.entity, raw["entity"] | "", sizeof(cover.entity));
  copyDisplayTextAscii(raw["name"] | "Cover", cover.name, sizeof(cover.name));
  strlcpy(cover.battery, raw["battery"] | "", sizeof(cover.battery));
  JsonObjectConst keys = raw["keys"].as<JsonObjectConst>();
  strlcpy(cover.keysDevice, keys["device"] | "", sizeof(cover.keysDevice));
  bool mapped = false;
  for (uint8_t k = 0; k < CVK_COUNT; k++) {
    strlcpy(cover.keys[k], keys[CV_KEY_NAMES[k]] | "", sizeof(cover.keys[k]));
    if (cover.keys[k][0]) mapped = true;
  }
  if (!strcmp(source, "homeassistant") && cover.entity[0]) cover.type = CV_SRC_HA;
  else if (mapped && cover.keysDevice[0]) cover.type = CV_SRC_KEYS;
  return cover.type != CV_SRC_NONE;
}

static void cvLoadSetup(CvSetup &setup, JsonObjectConst raw, uint8_t index) {
  const char *id = raw["id"] | "";
  if (id[0]) strlcpy(setup.id, id, sizeof(setup.id));
  else snprintf(setup.id, sizeof(setup.id), "cv%u", (unsigned)(index + 1));
  copyDisplayTextAscii(raw["name"] | "Covers", setup.name, sizeof(setup.name));
  setup.windows = strcmp(raw["layout"] | "windows", "list") != 0;
  setup.showAll = raw["showAll"] | true;
  for (JsonObjectConst cover : raw["covers"].as<JsonArrayConst>()) {
    if (setup.count >= CV_MAX_COVERS) break;
    if (cvLoadCover(setup.covers[setup.count], cover)) setup.count++;
  }
}

/* The named widget a page item points at, by id; the first if it names none
   or one since deleted. */
uint8_t cvSetupIndexById(const char *id) {
  if (!cvStorageReady() || !id || !id[0]) return 0;
  for (uint8_t i = 0; i < cvSetupCount; i++) {
    if (strcmp(cvSetups[i].id, id) == 0) return i;
  }
  return 0;
}

/* Reads widgets.covers: {setups:[...]}. What is known about an entity that
   is still listed carries over. */
void loadCoversSettings(JsonObjectConst widgets) {
  if (!cvStorageReady()) return;
  JsonArrayConst list = widgets["covers"]["setups"].as<JsonArrayConst>();
  uint8_t count = list.isNull() ? 1 : (uint8_t)constrain((int)list.size(), 1, (int)CV_MAX_SETUPS);
  CvSetup *setups = (CvSetup *)(psramFound() ? ps_calloc(count, sizeof(CvSetup))
                                             : calloc(count, sizeof(CvSetup)));
  CvRuntime *runtimes = (CvRuntime *)(psramFound() ? ps_calloc(count, sizeof(CvRuntime))
                                                   : calloc(count, sizeof(CvRuntime)));
  if (!setups || !runtimes) {
    free(setups); free(runtimes);
    Serial.println("Covers: no memory for the named widgets");
    return;
  }
  uint8_t n = 0;
  for (JsonObjectConst raw : list) {
    if (n >= count) break;
    cvLoadSetup(setups[n], raw, n);
    n++;
  }
  if (!n) {
    strlcpy(setups[0].id, "cv1", sizeof(setups[0].id));
    strlcpy(setups[0].name, "Covers", sizeof(setups[0].name));
    setups[0].windows = true;
    setups[0].showAll = true;
  }
  for (uint8_t i = 0; i < count; i++) {
    for (uint8_t c = 0; c < CV_MAX_COVERS; c++) {
      CvState &s = runtimes[i].covers[c];
      s.position = -1;
      s.target = -1;
      if (c >= setups[i].count || setups[i].covers[c].type != CV_SRC_HA) continue;
      for (uint8_t old = 0; old < cvSetupCount; old++) {
        for (uint8_t o = 0; o < cvSetups[old].count; o++) {
          if (cvSetups[old].covers[o].type == CV_SRC_HA &&
              !strcmp(cvSetups[old].covers[o].entity, setups[i].covers[c].entity)) {
            s = cvRuntimes[old].covers[o];
            s.dueAtMs = 0;
            s.batteryDueAtMs = 0;
            if (strcmp(cvSetups[old].covers[o].battery, setups[i].covers[c].battery)) {
              s.batteryLow = false;
            }
          }
        }
      }
    }
  }
  free(cvSetups);
  free(cvRuntimes);
  cvSetups = setups;
  cvRuntimes = runtimes;
  cvSetupCount = count;
  cvPending.action = CV_ACT_NONE;
  for (uint8_t i = 0; i < count; i++) {
    if (!setups[i].count) continue;
    Serial.printf("Widgets: covers \"%s\" (%s): %u cover%s, %s\n", setups[i].name, setups[i].id,
                  (unsigned)setups[i].count, setups[i].count == 1 ? "" : "s",
                  setups[i].windows ? "windows" : "list");
  }
}
