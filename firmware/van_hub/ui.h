#pragma once
// The screen's pages (320 x 170), drawn into a plain pixel buffer. No hardware calls: sim/sim.cpp renders the same
// code to pictures on a computer, so a new design can be looked at before flashing.
#include <stdint.h>

struct Picture { int w, h; const uint16_t *px; const uint8_t *a; };
struct Glyph { uint32_t cp, off; uint8_t w, h; int8_t x, y; uint16_t adv; };  // adv in 1/16 pixel
struct Font { int height, n; const Glyph *g; const uint8_t *d; };
extern const Picture scene_day, scene_night, scene_xmas, gift_box, gift_lid;
extern const Font f13, f16, f22, f30, f54, i20, i28;

static const int UI_W = 320, UI_H = 170;
enum UiPage : uint8_t { PG_HOME, PG_BATTERY, PG_DAY, PG_CLIMATE, PG_HUB, PG_COUNT };

struct Model {  // everything the pages show; NAN = not known, and then the page says so
  char title[41] = "", owner[25] = "";
  bool clock = false;  // is the time known
  int minutes = 0, day = 1, month = 1;
  // battery
  float soc, amps, volts, leftAh, hoursLeft;
  // charging
  float solarW, solarWh;
  struct Src { char name[24], state[20]; float w; bool stale; } src[4];
  int nsrc = 0;
  // climate
  struct Clim { char name[24]; float t, h; bool stale; } clim[4];
  int nclim = 0;
  char alarm[72] = "";
  int8_t hist[96];  // battery % per quarter of an hour, oldest first; -1 = no value
  // the hub itself
  bool setup = false, online = false, hotspot = false, demo = false, bleOff = false;
  char net[33] = "", ip[16] = "", apName[24] = "", apPass[64] = "", admin[64] = "", fw[12] = "";
  int ndev = 0, nlost = 0, heard = 0;
  uint32_t upMin = 0;
  const uint8_t *qr = nullptr;  // qrSize x qrSize, 1 = dark
  int qrSize = 0;
  Model();
};

struct Ui {
  uint8_t page = PG_HOME, prev = PG_HOME;
  uint32_t slideAt = 0;  // page change animation
  int8_t dir = 1;
  bool gift = false, dim = false;
  uint32_t openAt = 0;  // present being opened
  uint32_t shakeAt = 0;
  char note[40] = "";
  int progress = -1;  // update running, percent
};
void uiGo(Ui &u, int step, uint32_t now);
bool uiAnimated(const Ui &u, const Model &m, uint32_t now);      // needs a new frame soon
void uiDraw(uint16_t *fb, Ui &u, const Model &m, uint32_t now);  // fb: UI_W * UI_H, RGB565
bool uiNight(const Model &m);                                    // 23:00-07:00
