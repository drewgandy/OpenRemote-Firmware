// Desktop test of remote/covers_widget.h: the real widget code on real LVGL,
// with the rest of the firmware stood in for. See run.sh.
#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <lvgl.h>
#include <ArduinoJson.h>

using String = std::string;
using std::max;
using std::min;
#define constrain(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))

/* ------------------------------------------------ stand-ins for Arduino */
static uint32_t fakeMs = 1000;
static uint32_t millis() { return fakeMs; }
static bool psramFound() { return false; }
static void *ps_calloc(size_t n, size_t size) { return calloc(n, size); }
struct {
  void printf(const char *format, ...) {
    va_list args; va_start(args, format); ::vprintf(format, args); va_end(args);
  }
  void println(const char *text) { puts(text); }
} Serial;
struct HeapAllocator : ArduinoJson::Allocator {
  void *allocate(size_t n) override { return malloc(n); }
  void deallocate(void *p) override { free(p); }
  void *reallocate(void *p, size_t n) override { return realloc(p, n); }
} psramJsonAllocator;

/* ----------------------------------------------- stand-ins for the sketch */
bool displaySleeping = false;
unsigned long lastWakeMs = 0;
static const uint8_t HA_DATA_NONE = 0, HA_DATA_NUMBER = 1;
struct DeviceCommand {
  char id[48];
  char *haEntityId, *haService, *haDataKey, *haDataText;
  float haDataValue;
  bool haHasData, haShowState;
  uint8_t haDataKind;
  enum Kind : uint8_t { NONE, PARSED, HOMEASSISTANT } kind;
};
struct Device { const char *id; DeviceCommand *commands; uint16_t commandCount; };
enum RuntimeCommandResult : uint8_t { RUNTIME_COMMAND_SENT, RUNTIME_COMMAND_SKIPPED, RUNTIME_COMMAND_FAILED };

struct Sent { std::string service, entity, key; int value; };
static std::vector<Sent> sent;
static std::vector<std::string> keysSent;
static bool useDock = false;

void coversNoteCommand(const DeviceCommand &command, bool ok);
bool transmitIrCommand(const DeviceCommand &command) {
  sent.push_back({command.haService, command.haEntityId, command.haDataKey,
                  command.haHasData ? (int)command.haDataValue : -1});
  coversNoteCommand(command, true);
  return true;
}
static DeviceCommand blindCommands[3];
static Device blind = {"dev-blind", blindCommands, 3};
static Device *npFindDevice(const char *id) { return !strcmp(id, blind.id) ? &blind : nullptr; }
static DeviceCommand *npFindCommand(Device *device, const char *id) {
  if (!device) return nullptr;
  for (uint16_t i = 0; i < device->commandCount; i++)
    if (!strcmp(device->commands[i].id, id)) return &device->commands[i];
  return nullptr;
}
RuntimeCommandResult transmitRuntimeCommand(DeviceCommand *command) {
  keysSent.push_back(command->id);
  return RUNTIME_COMMAND_SENT;
}
bool homeAssistantShouldUseDock() { return useDock; }
bool homeAssistantConfigured() { return true; }
int homeAssistantRequest(const char *, const String &, const String &, String &, String &) { return -1; }

static bool npFetchTaskFailed = false;
static std::string fetching;
static bool npFetchBusy() { return !fetching.empty(); }
static bool npFetchStart(const char *entity) { fetching = entity; return true; }

static lv_color_t lvRgb(uint8_t r, uint8_t g, uint8_t b) { return lv_color_make(r, g, b); }
static lv_color_t textPrimary() { return lv_color_white(); }
static lv_color_t widgetMutedColour() { return lvRgb(170, 186, 204); }
static lv_color_t npAccent() { return lvRgb(90, 169, 255); }
static lv_color_t npKeyColour() { return lvRgb(36, 48, 63); }
static lv_obj_t *npBox(lv_obj_t *parent, int x, int y, int w, int h) {
  lv_obj_t *box = lv_obj_create(parent);
  lv_obj_remove_style_all(box);
  lv_obj_set_pos(box, x, y);
  lv_obj_set_size(box, w, h);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  return box;
}
static lv_obj_t *makeLabel(lv_obj_t *parent, const char *text, int x, int y,
                           const lv_font_t *font, lv_color_t colour) {
  lv_obj_t *label = lv_label_create(parent);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, colour, 0);
  lv_obj_set_pos(label, x, y);
  lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(label, LV_OBJ_FLAG_SCROLLABLE);
  return label;
}
static lv_obj_t *makeWidgetLabel(lv_obj_t *parent, const char *text, int x, int y,
                                 const lv_font_t *font, lv_color_t colour, int width = 0,
                                 lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
  lv_obj_t *label = makeLabel(parent, text, x, y, font, colour);
  if (width > 0) {
    lv_obj_set_width(label, width);
    lv_obj_set_height(label, lv_font_get_line_height(font));
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(label, align, 0);
  }
  return label;
}
static void setWidgetLabelText(lv_obj_t *label, const char *text) {
  if (label && strcmp(lv_label_get_text(label), text)) lv_label_set_text(label, text);
}
static lv_obj_t *glyphBar(lv_obj_t *parent, int x, int y, int w, int h, int radius, lv_color_t c) {
  lv_obj_t *shape = npBox(parent, x, y, w < 1 ? 1 : w, h < 1 ? 1 : h);
  lv_obj_set_style_radius(shape, radius, 0);
  lv_obj_set_style_bg_color(shape, c, 0);
  lv_obj_set_style_bg_opa(shape, LV_OPA_COVER, 0);
  return shape;
}
static void copyDisplayTextAscii(const char *source, char *out, size_t size) {
  snprintf(out, size, "%s", source);
}

static const uint8_t WIDGET_COVERS = 7;
static const lv_obj_flag_t COVERS_SIDEWAYS_FLAG = LV_OBJ_FLAG_USER_1;
struct CoversUi;
struct WidgetInstance { lv_obj_t *card; uint8_t kind; CoversUi *coversUi; };
static WidgetInstance widgetInstances[8], widgetExpandedInstances[2];
static uint8_t widgetInstanceCount = 0, widgetExpandedInstanceCount = 0;
static lv_obj_t *widgetExpandedOverlay = nullptr;
static bool widgetExpandedClosing = false;

#include "covers_widget.h"

/* --------------------------------------------------------------- screen */
static const int W = 240, H = 320;
static lv_color_t frame[W * H];
static lv_point_t finger = {0, 0};
static bool down = false;

static void flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *pixels) {
  for (int y = area->y1; y <= area->y2; y++)
    for (int x = area->x1; x <= area->x2; x++) frame[y * W + x] = *pixels++;
  lv_disp_flush_ready(drv);
}
static void readTouch(lv_indev_drv_t *, lv_indev_data_t *data) {
  data->point = finger;
  data->state = down ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}
static void run(int ms) {
  for (int t = 0; t < ms; t += 5) {
    fakeMs += 5;
    lv_tick_inc(5);
    lv_timer_handler();
    serviceCovers(fakeMs);
  }
}
static void drag(int x1, int y1, int x2, int y2) {
  finger = {(lv_coord_t)x1, (lv_coord_t)y1};
  down = true;
  run(40);
  for (int i = 1; i <= 16; i++) {
    finger = {(lv_coord_t)(x1 + (x2 - x1) * i / 16), (lv_coord_t)(y1 + (y2 - y1) * i / 16)};
    run(20);
  }
  down = false;
  run(80);
}
static void tap(int x, int y) {
  finger = {(lv_coord_t)x, (lv_coord_t)y};
  down = true;
  run(60);
  down = false;
  run(80);
}
static std::string outDir;
static void picture(const char *name) {
  lv_obj_invalidate(lv_scr_act());
  lv_refr_now(nullptr);
  FILE *f = fopen((outDir + "/" + name + ".ppm").c_str(), "wb");
  assert(f);
  fprintf(f, "P6 %d %d 255\n", W, H);
  for (int i = 0; i < W * H; i++) {
    lv_color32_t c;
    c.full = lv_color_to32(frame[i]);
    uint8_t rgb[3] = {c.ch.red, c.ch.green, c.ch.blue};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

/* ----------------------------------------------- the page and the view */
static lv_obj_t *page = nullptr;
static int tileClicks = 0;

static void styleCard(lv_obj_t *card) {
  lv_obj_set_style_bg_color(card, lvRgb(30, 42, 58), 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(card, 12, 0);
}
static void closeView() {
  if (!widgetExpandedOverlay) return;
  lv_obj_del(widgetExpandedOverlay);
  widgetExpandedOverlay = nullptr;
  widgetExpandedInstanceCount = 0;
}
void openWidgetFullScreen(lv_obj_t *, uint8_t kind, uint8_t custom) {
  assert(kind == WIDGET_COVERS);
  widgetExpandedOverlay = lv_obj_create(lv_scr_act());
  lv_obj_remove_style_all(widgetExpandedOverlay);
  lv_obj_set_pos(widgetExpandedOverlay, 6, 42);
  lv_obj_set_size(widgetExpandedOverlay, 228, 268);
  styleCard(widgetExpandedOverlay);
  lv_obj_clear_flag(widgetExpandedOverlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(widgetExpandedOverlay, [](lv_event_t *) { lv_async_call([](void *) { closeView(); }, nullptr); },
                      LV_EVENT_CLICKED, nullptr);
  widgetExpandedInstances[0] = {widgetExpandedOverlay, WIDGET_COVERS,
                                buildCoversFace(widgetExpandedOverlay, 228, 268, true, custom)};
  widgetExpandedInstanceCount = 1;
}

/* A page of one widget, `rows` tall, inside a strip that scrolls both ways
   as the firmware's page strip and content area do. */
static lv_obj_t *show(uint8_t setup, int rows) {
  closeView();
  widgetInstanceCount = 0;
  if (page) lv_obj_del(page);
  page = lv_obj_create(lv_scr_act());
  lv_obj_remove_style_all(page);
  lv_obj_set_size(page, W, H);
  lv_obj_t *wide = npBox(page, W + 50, H + 50, 1, 1);   // something to scroll to
  (void)wide;
  int height = rows * 52 - 8;
  lv_obj_t *card = lv_obj_create(page);
  lv_obj_remove_style_all(card);
  lv_obj_set_pos(card, 8, 44);
  lv_obj_set_size(card, 224, height);
  styleCard(card);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(card, [](lv_event_t *e) {
    if (lv_event_get_target(e) == lv_event_get_current_target(e)) tileClicks++;
  }, LV_EVENT_CLICKED, nullptr);
  widgetInstances[0] = {card, WIDGET_COVERS, buildCoversFace(card, 224, height, false, setup)};
  widgetInstanceCount = 1;
  run(100);
  return card;
}

static void answer(const char *entity, const char *state, int position, int features = 15) {
  char body[200];
  if (position >= 0)
    snprintf(body, sizeof(body), "{\"state\":\"%s\",\"attributes\":{\"current_position\":%d,\"supported_features\":%d}}",
             state, position, features);
  else
    snprintf(body, sizeof(body), "{\"state\":\"%s\",\"attributes\":{\"supported_features\":%d}}", state, features);
  coversHaResult(entity, 200, body, "");
}
static const char *K = "cover.kitchen", *L = "cover.left", *M = "cover.middle", *R = "cover.right";
static void usualStates() {
  answer(K, "open", 99);
  answer(L, "open", 100);
  answer(M, "open", 60);
  answer(R, "closed", 0);
}
static std::string textOf(lv_obj_t *label) { return label ? lv_label_get_text(label) : ""; }
static CoversUi *face() { return widgetInstances[0].coversUi; }
static CoversUi *view() { return widgetExpandedInstances[0].coversUi; }
static lv_point_t centre(lv_obj_t *obj) {
  lv_obj_update_layout(lv_scr_act());
  lv_area_t a;
  lv_obj_get_coords(obj, &a);
  return {(lv_coord_t)((a.x1 + a.x2) / 2), (lv_coord_t)((a.y1 + a.y2) / 2)};
}
static void tapOn(lv_obj_t *obj) { lv_point_t p = centre(obj); tap(p.x, p.y); }
static void dragTrack(CoversUi *ui, int item, int from, int to) {
  lv_obj_update_layout(lv_scr_act());
  lv_area_t a;
  lv_obj_get_coords(ui->items[item].drag, &a);
  int length = ui->items[item].trackLength;
  if (ui->face == CV_FACE_WINDOWS) {
    int x = (a.x1 + a.x2) / 2;
    drag(x, a.y1 + 3 + (100 - from) * length / 100, x, a.y1 + 3 + (100 - to) * length / 100);
  } else {
    int y = (a.y1 + a.y2) / 2;
    drag(a.x1 + 7 + from * length / 100, y, a.x1 + 7 + to * length / 100, y);
  }
}
static void expect(size_t count, const char *service = nullptr, const char *entity = nullptr, int value = -2) {
  if (sent.size() != count) {
    printf("expected %zu command(s), got %zu\n", count, sent.size());
    for (auto &s : sent) printf("  %s %s %d\n", s.service.c_str(), s.entity.c_str(), s.value);
    assert(false);
  }
  if (!count) return;
  const Sent &last = sent.back();
  if (service) { if (last.service != service) printf("service %s\n", last.service.c_str()); assert(last.service == service); }
  if (entity) { if (last.entity != entity) printf("entity %s\n", last.entity.c_str()); assert(last.entity == entity); }
  if (value != -2 && abs(last.value - value) > 3) { printf("value %d, wanted %d\n", last.value, value); assert(false); }
}

static const char *CONFIG = R"JSON({"widgets":{"covers":{"setups":[
 {"id":"deck","name":"Deck Shades","layout":"windows","covers":[
   {"source":"homeassistant","entity":"cover.left","name":"Left","battery":"binary_sensor.left_low"},
   {"source":"homeassistant","entity":"cover.middle","name":"Middle"},
   {"source":"homeassistant","entity":"cover.right","name":"Right"}]},
 {"id":"all","name":"All Shades","layout":"list","showAll":true,"covers":[
   {"source":"homeassistant","entity":"cover.kitchen","name":"Kitchen"},
   {"source":"homeassistant","entity":"cover.left","name":"Deck Left"},
   {"source":"homeassistant","entity":"cover.middle","name":"Deck Middle"},
   {"source":"homeassistant","entity":"cover.right","name":"Deck Right"}]},
 {"id":"kitchen","name":"Kitchen","covers":[
   {"source":"homeassistant","entity":"cover.kitchen","name":"Kitchen Shade","battery":"sensor.kitchen_battery"}]},
 {"id":"rf","name":"Bedroom Blind","covers":[
   {"source":"commands","name":"Bedroom Blind","keys":{"device":"dev-blind","open":"up","stop":"halt","close":"down"}}]},
 {"id":"four","name":"Four Windows","covers":[
   {"source":"homeassistant","entity":"cover.kitchen","name":"Kitchen"},
   {"source":"homeassistant","entity":"cover.left","name":"Left"},
   {"source":"homeassistant","entity":"cover.middle","name":"Middle"},
   {"source":"homeassistant","entity":"cover.right","name":"Right"}]},
 {"id":"six","name":"Six","layout":"list","covers":[
   {"source":"homeassistant","entity":"cover.a","name":"One"},
   {"source":"homeassistant","entity":"cover.b","name":"Two"},
   {"source":"homeassistant","entity":"cover.c","name":"Three"},
   {"source":"homeassistant","entity":"cover.d","name":"Four"},
   {"source":"homeassistant","entity":"cover.e","name":"Five"},
   {"source":"homeassistant","entity":"cover.f","name":"Six"}]},
 {"id":"empty","name":"New Covers","covers":[]}
]}}})JSON";
enum { DECK, ALL, KITCHEN, RF, FOUR, SIX, EMPTY };

int main(int argc, char **argv) {
  outDir = argc > 1 ? argv[1] : ".";
  const char *ids[] = {"up", "halt", "down"};
  for (int i = 0; i < 3; i++) strcpy(blindCommands[i].id, ids[i]);

  // ./test <out> <runtime.json>: load a configuration saved by WebConfig and
  // print what the remote makes of it.
  if (argc > 2) {
    std::string json;
    FILE *file = fopen(argv[2], "rb");
    assert(file);
    for (int c; (c = fgetc(file)) != EOF;) json += (char)c;
    fclose(file);
    JsonDocument saved;
    assert(!deserializeJson(saved, json));
    loadCoversSettings(saved["widgets"].as<JsonObjectConst>());
    for (uint8_t n = 0; n < cvSetupCount; n++) {
      const CvSetup &s = cvSetups[n];
      printf("%s \"%s\" %s all=%d\n", s.id, s.name, s.windows ? "windows" : "list", s.showAll);
      for (uint8_t i = 0; i < s.count; i++) {
        const CvCoverSettings &c = s.covers[i];
        printf("  type=%d name=\"%s\" entity=%s battery=%s keys=%s/%s/%s/%s\n", c.type, c.name,
               c.entity, c.battery, c.keysDevice, c.keys[0], c.keys[1], c.keys[2]);
      }
    }
    free(cvSetups);
    free(cvRuntimes);
    return 0;
  }

  lv_init();
  static lv_disp_draw_buf_t buffer;
  static lv_color_t pixels[W * H];
  lv_disp_draw_buf_init(&buffer, pixels, nullptr, W * H);
  static lv_disp_drv_t display;
  lv_disp_drv_init(&display);
  display.hor_res = W; display.ver_res = H;
  display.draw_buf = &buffer; display.flush_cb = flush;
  lv_disp_drv_register(&display);
  static lv_indev_drv_t touch;
  lv_indev_drv_init(&touch);
  touch.type = LV_INDEV_TYPE_POINTER; touch.read_cb = readTouch;
  lv_indev_drv_register(&touch);
  lv_obj_set_style_bg_color(lv_scr_act(), lvRgb(10, 16, 26), 0);

  JsonDocument config;
  assert(!deserializeJson(config, CONFIG));
  loadCoversSettings(config["widgets"].as<JsonObjectConst>());
  assert(cvSetupCount == 7);
  assert(cvSetupIndexById("kitchen") == KITCHEN && cvSetupIndexById("gone") == 0);

  /* Reading: one at a time, only what is on screen, covers before batteries. */
  show(DECK, 4);
  assert(coversPollWanted());
  std::vector<std::string> read;
  for (int i = 0; i < 4; i++) {
    pollCovers(millis());
    assert(!fetching.empty());
    read.push_back(fetching);
    std::string entity = fetching;
    fetching.clear();
    if (entity.rfind("cover.", 0) == 0) answer(entity.c_str(), "open", 100);
    else coversHaResult(entity.c_str(), 200, "{\"state\":\"off\"}", "");
  }
  assert((read == std::vector<std::string>{L, M, R, "binary_sensor.left_low"}));
  pollCovers(millis());
  assert(fetching.empty());          // nothing due for a few seconds
  fakeMs += 4100;
  pollCovers(millis());
  assert(!fetching.empty());
  fetching.clear();
  displaySleeping = true;
  assert(!coversPollWanted());
  displaySleeping = false;

  /* State text. */
  usualStates();
  show(KITCHEN, 1); run(50);
  assert(textOf(face()->items[0].state) == "Open");          // 99% reads Open
  picture("1-row-kitchen");
  show(DECK, 1);
  assert(textOf(face()->items[0].state) == "Mixed");
  picture("1-row-deck-mixed");
  answer(L, "opening", 40); answer(M, "opening", 40); answer(R, "opening", 40); run(50);
  assert(textOf(face()->items[0].state).rfind("Opening", 0) == 0);
  usualStates();

  /* One row: keys act on every cover, in one call; the name opens the view. */
  sent.clear();
  show(DECK, 1);
  tapOn(face()->items[0].keys[CVK_CLOSE]);
  expect(1, "cover.close_cover", "cover.left,cover.middle,cover.right", -1);
  assert(tileClicks == 0);
  tap(40, 60);
  assert(tileClicks == 1);
  assert(cvRuntimes[DECK].covers[0].watchUntilMs);          // read back promptly

  /* Two rows: drag the bar; a tap or an up-and-down movement sends nothing. */
  usualStates();
  answer(L, "open", 20); answer(M, "open", 20); answer(R, "open", 20);
  show(DECK, 2);
  assert(textOf(face()->items[0].state) == "20% open");
  picture("2-row-deck");
  sent.clear();
  dragTrack(face(), 0, 20, 70);
  expect(1, "cover.set_cover_position", "cover.left,cover.middle,cover.right", 70);
  assert(cvRuntimes[DECK].covers[1].target >= 67);
  assert(lv_obj_get_scroll_x(page) == 0);                    // the page stayed put
  picture("2-row-deck-after-drag");
  sent.clear();
  tapOn(face()->items[0].drag);
  expect(0);
  lv_point_t p = centre(face()->items[0].drag);
  drag(p.x, p.y, p.x + 2, p.y + 90);
  expect(0);
  lv_obj_scroll_to(page, 0, 0, LV_ANIM_OFF);
  dragTrack(face(), 0, 50, -20);
  expect(1, "cover.set_cover_position", nullptr, 0);

  /* Windows: drag one shade; sideways belongs to the page. */
  usualStates();
  lv_obj_scroll_to(page, 0, 0, LV_ANIM_OFF);
  show(DECK, 4);
  assert(face()->face == CV_FACE_WINDOWS && face()->itemCount == 3);
  assert(textOf(face()->items[1].state) == "60%");
  assert(textOf(face()->items[2].state) == "Closed");
  picture("4-row-windows");
  sent.clear();
  dragTrack(face(), 1, 60, 25);
  expect(1, "cover.set_cover_position", M, 25);
  assert(lv_obj_get_scroll_y(page) == 0);
  picture("4-row-windows-target");
  answer(M, "closing", 40); run(50);
  assert(textOf(face()->items[1].state) == "Closing");
  picture("4-row-windows-moving");
  answer(M, "open", 25); run(50);
  assert(cvRuntimes[DECK].covers[1].target < 0);             // arrived
  sent.clear();
  tapOn(face()->items[1].drag);
  expect(0);
  p = centre(face()->items[1].drag);
  drag(p.x + 20, p.y, p.x - 60, p.y + 4);
  expect(0);
  lv_obj_scroll_to(page, 0, 0, LV_ANIM_OFF); run(50);
  tapOn(face()->allKeys[CVK_OPEN]);
  expect(1, "cover.open_cover", "cover.left,cover.middle,cover.right", -1);
  tapOn(face()->allKeys[CVK_STOP]);
  expect(2, "cover.stop_cover", "cover.left,cover.middle,cover.right", -1);

  /* The dock relays one entity at a time. */
  useDock = true; sent.clear();
  tapOn(face()->allKeys[CVK_CLOSE]);
  expect(3, "cover.close_cover", R, -1);
  useDock = false;

  /* A low battery shows on that shade only. */
  assert(lv_obj_has_flag(face()->items[0].battery, LV_OBJ_FLAG_HIDDEN));
  coversHaResult("binary_sensor.left_low", 200, "{\"state\":\"on\"}", ""); run(50);
  assert(!lv_obj_has_flag(face()->items[0].battery, LV_OBJ_FLAG_HIDDEN));
  assert(lv_obj_has_flag(face()->items[1].battery, LV_OBJ_FLAG_HIDDEN));
  picture("4-row-windows-low-battery");

  /* Tapping a name opens that shade alone, with its own stop key. */
  sent.clear();
  tapOn(face()->items[2].nameZone);
  assert(widgetExpandedOverlay && view()->only == 2 && view()->itemCount == 1);
  picture("view-one-shade");
  tapOn(view()->allKeys[CVK_STOP]);
  expect(1, "cover.stop_cover", R, -1);
  dragTrack(view(), 0, 0, 55);
  expect(2, "cover.set_cover_position", R, 55);
  assert(widgetExpandedOverlay);
  tap(216, 58);                                              // the X
  assert(!widgetExpandedOverlay);

  show(DECK, 5);
  picture("5-row-windows");
  show(FOUR, 5);
  assert(face()->face == CV_FACE_WINDOWS && face()->itemCount == 4);
  picture("5-row-windows-four");

  /* List. */
  usualStates();
  show(ALL, 5);
  assert(face()->face == CV_FACE_LIST && face()->itemCount == 5);
  picture("5-row-list");
  sent.clear();
  tapOn(face()->items[0].keys[CVK_CLOSE]);
  expect(1, "cover.close_cover", "cover.kitchen,cover.left,cover.middle,cover.right", -1);
  tapOn(face()->items[1].keys[CVK_OPEN]);
  expect(2, "cover.open_cover", K, -1);
  tapOn(face()->items[3].nameZone);
  assert(widgetExpandedOverlay && view()->only == 2 && view()->face == CV_FACE_WINDOWS);
  closeView(); run(50);
  show(ALL, 4);
  picture("4-row-list");
  show(SIX, 4);
  assert(face()->face == CV_FACE_LIST && face()->itemCount == 7);
  picture("4-row-list-six-scrolls");
  sent.clear();
  p = centre(face()->items[1].keys[CVK_OPEN]);
  drag(p.x, p.y + 40, p.x, p.y - 20);
  expect(0);

  /* The view opened from a small tile shows every shade, and a name in it
     redraws the same view for that shade. */
  show(DECK, 2);
  openWidgetFullScreen(widgetInstances[0].card, WIDGET_COVERS, DECK);
  run(50);
  assert(view()->only == -1 && view()->face == CV_FACE_WINDOWS);
  picture("view-windows");
  tapOn(view()->items[0].nameZone);
  assert(view()->only == 0 && view()->itemCount == 1);
  closeView(); run(50);
  openWidgetFullScreen(widgetInstances[0].card, WIDGET_COVERS, ALL);
  run(50);
  picture("view-list");
  closeView(); run(50);

  /* One shade on a large tile; unavailable; no position. */
  usualStates();
  show(KITCHEN, 4);
  picture("4-row-single");
  coversHaResult("sensor.kitchen_battery", 200, "{\"state\":\"12\"}", ""); run(50);
  assert(!lv_obj_has_flag(face()->items[0].battery, LV_OBJ_FLAG_HIDDEN));
  answer(K, "unavailable", -1); run(50);
  assert(textOf(face()->items[0].state) == "Unavailable");
  sent.clear();
  tapOn(face()->allKeys[CVK_OPEN]);
  dragTrack(face(), 0, 50, 90);
  expect(0);
  picture("4-row-unavailable");
  answer(K, "closed", -1, 11); show(KITCHEN, 2);
  assert(textOf(face()->items[0].state) == "Closed");
  sent.clear();
  dragTrack(face(), 0, 10, 90);
  expect(0);
  tapOn(face()->items[0].keys[CVK_OPEN]);
  expect(1, "cover.open_cover", K, -1);

  /* A refresh with nothing new redraws nothing (the sketch refreshes faces
     every second). */
  usualStates();
  for (uint8_t setup : {DECK, ALL, KITCHEN}) {
    for (int rows : {1, 2, 4}) {
      show(setup, rows);
      lv_refr_now(nullptr);
      refreshCoversUi(face());
      assert(lv_disp_get_default()->inv_p == 0);
    }
  }

  /* Commands from another device: keys only. */
  sent.clear(); keysSent.clear();
  show(RF, 1);
  assert(textOf(face()->items[0].state) == "");
  tapOn(face()->items[0].keys[CVK_OPEN]);
  tapOn(face()->items[0].keys[CVK_STOP]);
  assert((keysSent == std::vector<std::string>{"up", "halt"}));
  expect(0);
  picture("1-row-commands");
  show(RF, 2);
  assert(!face()->items[0].drag);
  picture("2-row-commands");
  show(RF, 4);
  assert(face()->face == CV_FACE_BUTTONS);
  tapOn(face()->items[0].keys[CVK_CLOSE]);
  assert(keysSent.back() == "down");
  picture("4-row-commands");

  show(EMPTY, 2); picture("2-row-empty");
  show(EMPTY, 4);

  /* Taken away while a finger is on it. */
  usualStates();
  show(DECK, 4);
  p = centre(face()->items[0].drag);
  finger = p; down = true; run(40);
  finger.y += 30; run(40);
  show(KITCHEN, 4);
  down = false; run(100);

  /* Reloading keeps what is known. */
  usualStates();
  loadCoversSettings(config["widgets"].as<JsonObjectConst>());
  assert(cvRuntimes[DECK].covers[1].position == 60);
  JsonDocument nothing;
  loadCoversSettings(nothing.as<JsonObjectConst>());
  assert(cvSetupCount == 1 && cvSetups[0].count == 0);

  puts("covers widget: all checks passed");
  closeView();
  lv_obj_del(page);
  free(cvSetups);
  free(cvRuntimes);
  return 0;
}
