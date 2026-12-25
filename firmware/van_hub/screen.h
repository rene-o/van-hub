#pragma once
// Screen, buttons and touch of the LilyGO T-Display S3. On a board without a screen everything here is empty.
// Pages are drawn in ui.cpp. Buttons: short = page back / forward, hold = brightness (sample values on the hub page
// during set-up), hold both = turn the picture 180 degrees. Touch version: swipe = pages, tap = wake.
#include "ui.h"

#ifdef ARDUINO_LILYGO_T_DISPLAY_S3
#include <Wire.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_st7789.h>
#include <esp_lcd_panel_vendor.h>
#include <qrcode.h>

extern char apName[24];
extern bool apOn, setupMode();
static uint16_t *fb = nullptr, *dma = nullptr;
static const int BAND = 17;
static esp_lcd_panel_handle_t panel = nullptr;
static SemaphoreHandle_t lcdDone, frameMux;
static Ui ui;
static volatile bool demoOn = false, screenOn = false;
static volatile int uiCmd = 0;  // from the console: 1..5 = page, 10 = open present, 11 = samples, 12 = turn, 13 = snow
static bool flip = false, isTouch = false;
static uint8_t level = 12, blNow = 0, qrBuf[45 * 45];
static int qrSide = 0;
static uint32_t lastPress = 1, frames = 0, frameMax = 0;

static bool IRAM_ATTR lcdSent(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *) {
  BaseType_t w = 0;
  xSemaphoreGiveFromISR(lcdDone, &w);
  return w == pdTRUE;
}
static void backlight(uint8_t v) {  // the driver chip has 16 steps and counts pulses; 0 = off
  if (v == blNow) return;
  if (!v) { digitalWrite(LCD_BL, LOW); delay(3); blNow = 0; return; }
  if (!blNow) { digitalWrite(LCD_BL, HIGH); blNow = 16; delayMicroseconds(30); }
  int n = (16 + blNow - v) % 16;
  static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  portENTER_CRITICAL(&mux);
  while (n--) { digitalWrite(LCD_BL, LOW); delayMicroseconds(1); digitalWrite(LCD_BL, HIGH); delayMicroseconds(1); }
  portEXIT_CRITICAL(&mux);
  blNow = v;
}
static void pushFrame() {
  for (int y = 0; y < UI_H; y += BAND) {
    xSemaphoreTake(lcdDone, pdMS_TO_TICKS(200));
    memcpy(dma, fb + y * UI_W, UI_W * BAND * 2);
    esp_lcd_panel_draw_bitmap(panel, 0, y, UI_W, y + BAND, dma);
  }
  xSemaphoreTake(lcdDone, pdMS_TO_TICKS(200));
  xSemaphoreGive(lcdDone);
}
static void orient() { esp_lcd_panel_mirror(panel, flip, !flip); }
static bool lcdBegin() {
  pinMode(LCD_POWER_ON, OUTPUT); digitalWrite(LCD_POWER_ON, HIGH);
  pinMode(LCD_BL, OUTPUT); digitalWrite(LCD_BL, LOW);
  pinMode(LCD_RD, OUTPUT); digitalWrite(LCD_RD, HIGH);
  pinMode(BUTTON_1, INPUT_PULLUP);
  pinMode(BUTTON_2, INPUT_PULLUP);
  lcdDone = xSemaphoreCreateBinary();
  xSemaphoreGive(lcdDone);
  frameMux = xSemaphoreCreateMutex();
  fb = (uint16_t *)heap_caps_calloc(UI_W * UI_H, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  dma = (uint16_t *)heap_caps_aligned_alloc(64, UI_W * BAND * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
  if (!fb || !dma) return false;
  esp_lcd_i80_bus_config_t bc = {};
  bc.dc_gpio_num = LCD_DC; bc.wr_gpio_num = LCD_WR; bc.clk_src = LCD_CLK_SRC_DEFAULT;
  const int d[] = {LCD_D0, LCD_D1, LCD_D2, LCD_D3, LCD_D4, LCD_D5, LCD_D6, LCD_D7};
  for (int i = 0; i < 8; i++) bc.data_gpio_nums[i] = d[i];
  bc.bus_width = 8; bc.max_transfer_bytes = UI_W * BAND * 2; bc.dma_burst_size = 64;
  esp_lcd_i80_bus_handle_t bus;
  if (esp_lcd_new_i80_bus(&bc, &bus) != ESP_OK) return false;
  esp_lcd_panel_io_i80_config_t ic = {};
  ic.cs_gpio_num = LCD_CS; ic.pclk_hz = 16000000; ic.trans_queue_depth = 4; ic.on_color_trans_done = lcdSent;
  ic.lcd_cmd_bits = 8; ic.lcd_param_bits = 8; ic.dc_levels.dc_data_level = 1; ic.flags.swap_color_bytes = 1;
  esp_lcd_panel_io_handle_t io;
  if (esp_lcd_new_panel_io_i80(bus, &ic, &io) != ESP_OK) return false;
  esp_lcd_panel_dev_config_t pc = {};
  pc.reset_gpio_num = LCD_RES; pc.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB; pc.bits_per_pixel = 16;
  if (esp_lcd_new_panel_st7789(io, &pc, &panel) != ESP_OK) return false;
  esp_lcd_panel_reset(panel);
  esp_lcd_panel_init(panel);
  esp_lcd_panel_invert_color(panel, true);
  esp_lcd_panel_swap_xy(panel, true);
  orient();
  esp_lcd_panel_set_gap(panel, 0, 35);
  static const struct { uint8_t c, n, d[14]; } tune[] = {  // LilyGO's own values for this glass
    {0xB2, 5, {0x0B, 0x0B, 0x00, 0x33, 0x33}}, {0xB7, 1, {0x75}}, {0xBB, 1, {0x28}}, {0xC0, 1, {0x2C}}, {0xC2, 1, {0x01}}, {0xC3, 1, {0x1F}}, {0xC6, 1, {0x13}}, {0xD0, 2, {0xA4, 0xA1}}, {0xD6, 1, {0xA1}},
    {0xE0, 14, {0xF0, 0x05, 0x0A, 0x06, 0x06, 0x03, 0x2B, 0x32, 0x43, 0x36, 0x11, 0x10, 0x2B, 0x32}}, {0xE1, 14, {0xF0, 0x08, 0x0C, 0x0B, 0x09, 0x24, 0x2B, 0x22, 0x43, 0x38, 0x15, 0x16, 0x2F, 0x37}}};
  for (auto &t : tune) esp_lcd_panel_io_tx_param(io, t.c, t.d, t.n);
  esp_lcd_panel_disp_on_off(panel, true);
  return true;
}

// ---------- touch (only on the "Touch" version): CST816/CST820 at 0x15 ----------
static bool touchRead(int &x, int &y) {
  Wire.beginTransmission(0x15);
  Wire.write(0x02);
  if (Wire.endTransmission(false) || Wire.requestFrom(0x15, 5) != 5) return false;
  uint8_t b[5];
  for (auto &v : b) v = Wire.read();
  if ((b[0] & 15) == 0 || (b[0] & 15) > 2) return false;
  int px = (b[1] & 15) << 8 | b[2], py = (b[3] & 15) << 8 | b[4];  // portrait: 170 x 320
  x = py; y = UI_H - 1 - px;
  if (flip) { x = UI_W - 1 - x; y = UI_H - 1 - y; }
  return true;
}
static void touchBegin() {
  pinMode(TP_RESET, OUTPUT); digitalWrite(TP_RESET, LOW); delay(20); digitalWrite(TP_RESET, HIGH); delay(60);
  pinMode(TP_INIT, INPUT_PULLUP);
  Wire.begin(SDA, SCL, 400000);
  Wire.setTimeOut(20);
  for (int i = 0; i < 5 && !isTouch; i++) { Wire.beginTransmission(0x15); isTouch = Wire.endTransmission() == 0; delay(10); }
  bool other = false;
  if (!isTouch) { Wire.beginTransmission(0x1A); other = Wire.endTransmission() == 0; }
  logMsg("screen: touch %s", isTouch ? "found" : other ? "chip 0x1A found, not supported yet" : "not present, buttons only");
  if (!isTouch) Wire.end();
}

// ---------- what the pages show ----------
static void fillSamples(Model &m) {  // shown only on request and always marked SAMPLE
  m.soc = 78; m.amps = 8.4; m.volts = 13.4; m.leftAh = 156; m.solarW = 212; m.solarWh = 840; m.alarm[0] = 0;
  m.nsrc = 3; m.src[0] = {"Roof solar", "bulk", 142, false}; m.src[1] = {"Solar blanket", "bulk", 70, false}; m.src[2] = {"Alternator", "off", NAN, false};
  m.nclim = 2; m.clim[0] = {"Living area", 21.4, 48, false}; m.clim[1] = {"Bed", 18.9, 56, false};
  for (int i = 0; i < 96; i++) m.hist[i] = 62 + 18 * sinf(i / 96.0f * 6.28f + 2.4f) + i / 24;
  m.demo = true;
}
static void fillModel(Model &m) {
  m = Model();
  strlcpy(m.title, cfg.title.c_str(), sizeof m.title);
  strlcpy(m.owner, cfg.owner.c_str(), sizeof m.owner);
  strlcpy(m.fw, FW_VERSION, sizeof m.fw);
  strlcpy(m.apName, apName, sizeof m.apName);
  m.setup = setupMode();
  if (m.setup) {  // only until the first Wi-Fi network is entered
    strlcpy(m.apPass, cfg.apPass.c_str(), sizeof m.apPass);
    strlcpy(m.admin, cfg.adminPass.c_str(), sizeof m.admin);
    m.qr = qrBuf;
    m.qrSize = qrSide;
  }
  m.online = WiFi.status() == WL_CONNECTED;
  m.hotspot = apOn;
  if (m.online) { strlcpy(m.net, WiFi.SSID().c_str(), sizeof m.net); strlcpy(m.ip, WiFi.localIP().toString().c_str(), sizeof m.ip); }
  m.upMin = millis() / 60000;
  if (uint32_t t = nowEpoch()) {
    time_t loc = t + cfg.tzMin * 60;
    struct tm g;
    gmtime_r(&loc, &g);
    m.clock = true; m.minutes = g.tm_hour * 60 + g.tm_min; m.day = g.tm_mday; m.month = g.tm_mon + 1;
  }
  Summary s = summarize();
  m.soc = s.soc; m.amps = s.amps; m.volts = s.volts; m.leftAh = s.leftAh; m.hoursLeft = s.hoursLeft; m.solarW = s.solarW; m.solarWh = s.solarWh;
  m.ndev = s.ndev; m.nlost = s.nlost; m.heard = s.heard;
  m.bleOff = !bleOn && millis() > 10000;
  strlcpy(m.alarm, s.alarm, sizeof m.alarm);
  memcpy(m.hist, hist, sizeof m.hist);
  DEV_LOCK();
  for (auto &d : devs) {
    if (!d.used) continue;
    const Vals &v = d.vals;
    bool stale = !d.okMs || passed(d.okMs, staleAfterMs(d));
    if (d.kind == K_THERMO) {
      if (m.nclim < 4) { auto &c = m.clim[m.nclim++]; strlcpy(c.name, d.name, sizeof c.name); c.t = v.get("temp_c"); c.h = v.get("humidity"); c.stale = stale; }
      continue;
    }
    bool vic = d.kind == K_VICTRON;
    if (!(d.kind == K_REN_CTRL || d.kind == K_REN_DCDC || (vic && (d.vtype == 0x01 || d.vtype == 0x04 || d.vtype == 0x08 || d.vtype == 0x0F))) || m.nsrc >= 4) continue;
    auto &c = m.src[m.nsrc++];
    strlcpy(c.name, d.name, sizeof c.name);
    strlcpy(c.state, v.state[0] ? v.state : "waiting", sizeof c.state);
    c.stale = stale;
    c.w = d.kind == K_REN_DCDC ? addTo(v.get("solar_w"), v.get("alternator_w")) : d.vtype == 0x0F && vic ? v.get("output_v") * v.get("output_a") : d.vtype == 0x08 && vic ? v.get("battery_v") * v.get("battery_a") : v.get("solar_w");
  }
  DEV_UNLOCK();
  if (demoOn) fillSamples(m);
}

static void note(const char *t) { strlcpy(ui.note, t, sizeof ui.note); }
static void keep(const char *k, int v) { prefs.begin("ui", false); prefs.putInt(k, v); prefs.end(); }
static bool wake() {  // true if this press only woke the screen
  bool was = ui.dim || !blNow;
  lastPress = stamp();
  ui.dim = false;
  return was;
}
static void openGift() {
  if (ui.gift && !ui.openAt) { ui.openAt = stamp(); keep("opened", 1); ui.page = setupMode() ? PG_HUB : PG_HOME; }
}
static void go(int step) {
  if (wake()) return;
  if (ui.gift) openGift(); else uiGo(ui, step, stamp());
}
static void onHold() {
  if (wake() || ui.gift) return;
  if (ui.page == PG_HUB && setupMode()) { demoOn = !demoOn; note(demoOn ? "Sample values on" : "Sample values off"); return; }
  level = level > 12 ? 4 : level > 8 ? 16 : level > 4 ? 12 : 8;
  keep("bright", level);
  char b[24];
  snprintf(b, sizeof b, "Brightness %d of 4", level / 4);
  note(b);
}
static void turn() { flip = !flip; orient(); keep("flip", flip); note("Picture turned"); lastPress = stamp(); }

static void inputs() {
  static bool was[2], held = false, both = false;
  static uint32_t t0 = 0;
  bool a = !digitalRead(BUTTON_1), b = !digitalRead(BUTTON_2);
  if ((a || b) && !was[0] && !was[1]) { t0 = stamp(); held = both = false; }
  if (a && b) both = true;
  if ((a || b) && !held && passed(t0, both ? 1500 : 900)) { held = true; if (both) { if (a && b) turn(); } else onHold(); }
  if (!a && !b && (was[0] || was[1]) && !held && !both && passed(t0, 25)) go((was[0] ? -1 : 1) * (flip ? -1 : 1));
  if (!((a || b) && (was[0] || was[1]))) { was[0] = a; was[1] = b; }  // remember which one was pressed first

  if (isTouch) {
    static bool down = false, used = false;
    static int x0, y0, x1, y1;
    static uint32_t tt = 0;
    int x, y;
    if (touchRead(x, y)) {
      if (!down) { down = true; used = false; x0 = x; y0 = y; tt = stamp(); }
      x1 = x; y1 = y;
      if (!used && !ui.gift && abs(x - x0) > 45 && abs(x - x0) > 2 * abs(y - y0)) { used = true; go(x < x0 ? 1 : -1); }
      if (!used && abs(x - x0) < 15 && abs(y - y0) < 15 && passed(tt, 900)) { used = true; onHold(); }
    } else if (down) {
      down = false;
      logMsg("touch %d,%d to %d,%d", x0, y0, x1, y1);
      if (!used && !wake()) { if (ui.gift) openGift(); else if (ui.page == PG_HOME) ui.shakeAt = stamp(); }
    }
  }
  if (uiCmd) {
    int c = uiCmd;
    uiCmd = 0;
    wake();
    if (c <= PG_COUNT) { ui.gift = false; uiGo(ui, c - 1 - ui.page, stamp()); }
    else if (c == 10) openGift();
    else if (c == 11) demoOn = !demoOn;
    else if (c == 12) turn();
    else if (c == 13) ui.shakeAt = stamp();
  }
}

static void screenTask(void *) {
  static Model m;
  uint32_t drawn = 0, modelAt = 0, noteAt = 0;
  uint8_t bl = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(10));
    uint32_t now = millis();
    uint8_t page = ui.page;
    bool dim = ui.dim, gift = ui.gift, demo = demoOn;
    inputs();
    if (ui.note[0] && !noteAt) noteAt = stamp();
    if (noteAt && passed(noteAt, 1600)) { ui.note[0] = 0; noteAt = 0; drawn = 0; }
    if (!modelAt || passed(modelAt, 1000) || demo != demoOn) { fillModel(m); modelAt = stamp(); }
    bool night = uiNight(m), busy = ui.gift || (m.setup && !passed(1, 1800000));
    if (!ui.dim && !busy && passed(lastPress, night ? 30000 : 180000)) { ui.dim = true; ui.page = PG_BATTERY; ui.slideAt = 0; }
    bl = ui.progress >= 0 ? 12 : ui.dim ? (night && !m.alarm[0] ? 0 : 1) : night ? min<int>(level, 5) : level;
    bool change = page != ui.page || dim != ui.dim || gift != ui.gift || demo != demoOn || uiAnimated(ui, m, millis()) || ui.note[0] || ui.progress >= 0;
    if (bl == 0 && blNow == 0) continue;
    if (!drawn || (change && passed(drawn, 33)) || passed(drawn, 1000)) {
      uint32_t t = millis();
      xSemaphoreTake(frameMux, portMAX_DELAY);
      uiDraw(fb, ui, m, t);
      xSemaphoreGive(frameMux);
      pushFrame();
      drawn = stamp();
      frames++;
      frameMax = max(frameMax, (uint32_t)(millis() - t));
    }
    if (frames > 1 || bl == 0) backlight(bl);
    (void)now;
  }
}

static void qrMake() {
  String t = "WIFI:T:WPA;S:" + String(apName) + ";P:" + cfg.apPass + ";;";
  esp_qrcode_config_t q = ESP_QRCODE_CONFIG_DEFAULT();
  q.max_qrcode_version = 6;
  q.display_func = [](esp_qrcode_handle_t h) {
    qrSide = min(45, esp_qrcode_get_size(h));
    for (int y = 0; y < qrSide; y++) for (int x = 0; x < qrSide; x++) qrBuf[y * qrSide + x] = esp_qrcode_get_module(h, x, y);
  };
  if (esp_qrcode_generate(&q, t.c_str()) != ESP_OK) qrSide = 0;
}
void screenBegin() {
  prefs.begin("ui", false);
  flip = prefs.getInt("flip", 0);
  level = constrain((int)prefs.getInt("bright", 12), 4, 16);
  ui.gift = !prefs.getInt("opened", 0);
  prefs.end();
  if (!lcdBegin()) { logMsg("screen: could not start"); return; }
  touchBegin();
  if (setupMode()) { qrMake(); ui.page = PG_HUB; }
  lastPress = stamp();
  screenOn = xTaskCreatePinnedToCore(screenTask, "screen", 8192, nullptr, 1, nullptr, 1) == pdPASS;
  logMsg("screen: on");
}
void screenProgress(int pct) { ui.progress = pct; }
String screenJson() {
  return ",\"screen\":{\"on\":" + String(screenOn ? "true" : "false") + ",\"touch\":" + (isTouch ? "true" : "false") + ",\"page\":" + ui.page + ",\"dim\":" + (ui.dim ? "true" : "false") + ",\"backlight\":" + blNow +
         ",\"frames\":" + frames + ",\"frame_ms_max\":" + frameMax + ",\"samples\":" + (demoOn ? "true" : "false") + "}";
}
bool screenCommand(const String &c, const String &a) {
  if (c == "page" && a.toInt() >= 1 && a.toInt() <= PG_COUNT) uiCmd = a.toInt();
  else if (c == "open") uiCmd = 10;
  else if (c == "samples") uiCmd = 11;
  else if (c == "turn") uiCmd = 12;
  else if (c == "snow") uiCmd = 13;
  else return false;
  return true;
}
void screenShot(WebServer &s) {  // BMP, 16 bit
  if (!screenOn) { s.send(404, "text/plain", "no screen"); return; }
  const uint32_t size = UI_W * UI_H * 2;
  uint8_t h[66] = {'B', 'M'};
  auto w32 = [&](int o, uint32_t v) { memcpy(h + o, &v, 4); };
  w32(2, 66 + size); w32(10, 66); w32(14, 40); w32(18, UI_W); w32(22, (uint32_t)-UI_H); h[26] = 1; h[28] = 16; w32(30, 3); w32(34, size); w32(54, 0xF800); w32(58, 0x07E0); w32(62, 0x001F);
  uint16_t *copy = (uint16_t *)ps_malloc(size);
  if (!copy) { s.send(500, "text/plain", "no memory"); return; }
  xSemaphoreTake(frameMux, portMAX_DELAY);
  memcpy(copy, fb, size);
  xSemaphoreGive(frameMux);
  s.setContentLength(66 + size);
  s.send(200, "image/bmp", "");
  s.sendContent((const char *)h, 66);
  for (int y = 0; y < UI_H; y += 10) s.sendContent((const char *)(copy + y * UI_W), UI_W * 20);
  free(copy);
}
static const char SCREEN_HELP[] = "screen: page <1-5> | open | samples | turn | snow";
#else
void screenBegin() {}
void screenProgress(int) {}
String screenJson() { return ""; }
bool screenCommand(const String &, const String &) { return false; }
void screenShot(WebServer &s) { s.send(404, "text/plain", "no screen"); }
static const char SCREEN_HELP[] = "";
#endif
