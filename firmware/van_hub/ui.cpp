#include "ui.h"
#include "icons.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// ---------- colours: change these to restyle the screen ----------
static const uint32_t BG = 0x0B0E13, INK = 0xF3F5F8, SOFT = 0xB4BDCA, MUTED = 0x7F8A9B, CARD = 0x161B23, LINE = 0x2A323E,
                      GOOD = 0x3FCF8E, WARN = 0xF2B441, BAD = 0xFF6464, SUN = 0xF5C142, COLD = 0x62B4FF, USE = 0xF07F5A;

Model::Model() {
  soc = amps = volts = leftAh = hoursLeft = solarW = solarWh = NAN;
  memset(hist, -1, sizeof hist);
}

// ---------- drawing ----------
static uint16_t *F;  // current target
static int OX = 0;   // horizontal shift while sliding
static uint16_t rgb(uint32_t c) { return (c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31); }
static void blend(int x, int y, uint16_t c, int a) {  // a: 0..255
  x += OX;
  if (x < 0 || y < 0 || x >= UI_W || y >= UI_H || a <= 0) return;
  uint16_t &p = F[y * UI_W + x];
  if (a >= 255) { p = c; return; }
  uint32_t k = (a + 4) >> 3, b = (p | (uint32_t)p << 16) & 0x07E0F81F, f = (c | (uint32_t)c << 16) & 0x07E0F81F;
  b = (b + (((f - b) * k) >> 5)) & 0x07E0F81F;
  p = b | b >> 16;
}
static void fill(int x, int y, int w, int h, uint32_t col, int a = 255) {
  uint16_t c = rgb(col);
  for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) blend(i, j, c, a);
}
static int cover(float d) { return d <= -0.5f ? 255 : d >= 0.5f ? 0 : (int)((0.5f - d) * 255); }  // soft edge from a distance
static void card(int x, int y, int w, int h, uint32_t col, float r = 9, int alpha = 255) {
  uint16_t c = rgb(col);
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      float dx = fmaxf(fmaxf(r - i - 0.5f, i + 0.5f - (w - r)), 0), dy = fmaxf(fmaxf(r - j - 0.5f, j + 0.5f - (h - r)), 0);
      blend(x + i, y + j, c, (dx > 0 && dy > 0 ? cover(sqrtf(dx * dx + dy * dy) - r) : 255) * alpha / 255);
    }
}
static void disc(float cx, float cy, float r, uint32_t col, int alpha = 255) {
  uint16_t c = rgb(col);
  for (int y = cy - r - 1; y <= cy + r + 1; y++)
    for (int x = cx - r - 1; x <= cx + r + 1; x++) blend(x, y, c, cover(hypotf(x + 0.5f - cx, y + 0.5f - cy) - r) * alpha / 255);
}
static void ring(float cx, float cy, float r, float th, float pct, uint32_t col, uint32_t track) {  // 270 degrees, open at the bottom
  const float A0 = 135 * M_PI / 180, SW = 270 * M_PI / 180;
  float end = SW * fminf(fmaxf(pct, 0), 100) / 100;
  uint16_t c = rgb(col), t = rgb(track);
  auto cap = [&](float a, float x, float y) { return hypotf(x - cx - cosf(A0 + a) * r, y - cy - sinf(A0 + a) * r) - th / 2; };
  for (int y = cy - r - th; y <= cy + r + th; y++)
    for (int x = cx - r - th; x <= cx + r + th; x++) {
      float px = x + 0.5f, py = y + 0.5f, d = fabsf(hypotf(px - cx, py - cy) - r) - th / 2;
      if (d > 1) continue;
      float a = atan2f(py - cy, px - cx) - A0;
      while (a < 0) a += 2 * M_PI;
      blend(x, y, t, cover(a <= SW ? d : fminf(cap(0, px, py), cap(SW, px, py))));
      if (pct > 0) blend(x, y, c, cover(a <= end ? d : fminf(cap(0, px, py), cap(end, px, py))));
    }
}
static void line(float x0, float y0, float x1, float y1, float th, uint32_t col) {
  uint16_t c = rgb(col);
  float dx = x1 - x0, dy = y1 - y0, L = dx * dx + dy * dy;
  for (int y = fminf(y0, y1) - th; y <= fmaxf(y0, y1) + th; y++)
    for (int x = fminf(x0, x1) - th; x <= fmaxf(x0, x1) + th; x++) {
      float k = L > 0 ? fminf(fmaxf(((x + 0.5f - x0) * dx + (y + 0.5f - y0) * dy) / L, 0), 1) : 0;
      blend(x, y, c, cover(hypotf(x + 0.5f - x0 - k * dx, y + 0.5f - y0 - k * dy) - th / 2));
    }
}
static void image(const Picture &p, int x, int y) {
  for (int j = 0; j < p.h; j++) for (int i = 0; i < p.w; i++) blend(x + i, y + j, p.px[j * p.w + i], p.a ? p.a[j * p.w + i] : 255);
}

// ---------- text (UTF-8) ----------
static uint32_t next(const char *&s) {
  uint8_t c = *s++;
  if (c < 0x80) return c;
  int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  uint32_t v = n == 3 ? c & 7 : n == 2 ? c & 15 : c & 31;
  while (n-- && (*s & 0xC0) == 0x80) v = v << 6 | (*s++ & 63);
  return v;
}
static const Glyph *find(const Font &f, uint32_t cp) {
  int a = 0, b = f.n - 1;
  while (a <= b) { int m = (a + b) / 2; if (f.g[m].cp == cp) return f.g + m; if (f.g[m].cp < cp) a = m + 1; else b = m - 1; }
  return nullptr;
}
static int width(const Font &f, const char *s) { int w = 0; while (*s) { auto *g = find(f, next(s)); if (g) w += g->adv; } return (w + 8) / 16; }
// align: 0 = x is the left edge, 1 = centre, 2 = right edge. maxw > 0: shortened with "…"
static int text(const Font &f, int x, int y, uint32_t col, const char *s, int align = 0, int maxw = 0) {
  char cut[96];
  if (maxw > 0 && width(f, s) > maxw) {
    size_t n = strnlen(s, sizeof cut - 5);
    memcpy(cut, s, n);
    do {
      while (n && (cut[n - 1] & 0xC0) == 0x80) n--;
      if (n) n--;
      while (n && cut[n - 1] == ' ') n--;
      strcpy(cut + n, "\xE2\x80\xA6");
    } while (n && width(f, cut) > maxw);
    s = cut;
  }
  int w = width(f, s), px = (align == 1 ? x - w / 2 : align == 2 ? x - w : x) * 16;
  uint16_t c = rgb(col);
  while (*s) {
    auto *g = find(f, next(s));
    if (!g) continue;
    const uint8_t *d = f.d + g->off;
    int gx = (px + 8) / 16 + g->x;
    for (int j = 0, k = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++, k++) { int v = k & 1 ? d[k / 2] & 15 : d[k / 2] >> 4; if (v) blend(gx + i, y + g->y + j, c, v * 17); }
    px += g->adv;
  }
  return w;
}
static void textShadow(const Font &f, int x, int y, uint32_t col, const char *s, int align = 0, int maxw = 0) { text(f, x + 1, y + 1, 0x08121F, s, align, maxw); text(f, x, y, col, s, align, maxw); }

// ---------- numbers ----------
#define MINUS "\xE2\x88\x92"
static const char *num(char *b, size_t n, float v, int dec, const char *unit, bool sign = false) {
  if (isnan(v)) snprintf(b, n, "\xE2\x80\x93");
  else {
    if (fabsf(v) < 0.5f * powf(10, -dec)) v = 0;
    snprintf(b, n, "%s%.*f%s", v < 0 ? MINUS : sign && v > 0 ? "+" : "", dec, fabsf(v), unit);
  }
  return b;
}
static uint32_t socColor(float s) { return s < 20 ? BAD : s < 40 ? WARN : GOOD; }
bool uiNight(const Model &m) { return m.clock && (m.minutes >= 23 * 60 || m.minutes < 7 * 60); }
static bool dark(const Model &m) { return m.clock && (m.minutes >= 18 * 60 || m.minutes < 7 * 60); }
static bool festive(const Model &m) { return m.clock && ((m.month == 12 && m.day >= 24) || (m.month == 1 && m.day <= 6)); }
static bool christmas(const Model &m) { return m.clock && m.month == 12 && m.day >= 24 && m.day <= 26; }

// ---------- pages ----------
static void snow(uint32_t now, float speed, int n) {
  for (int i = 0; i < n; i++) {
    uint32_t h = i * 2654435761u;
    float v = 14 + (h >> 8 & 31), x0 = h >> 16 & 511, ph = i * 1.7f, t = now / 1000.0f;
    float y = fmodf((h >> 4 & 255) + t * v * speed, UI_H + 8) - 4, x = fmodf(x0 + 9 * sinf(t * 0.9f * speed + ph), UI_W);
    disc(x, y, 0.8f + (i % 3) * 0.5f, 0xFFFFFF, 150 + 35 * (i % 4));
  }
}
static void home(const Model &m, const Ui &u, uint32_t now) {
  bool xm = festive(m), nt = dark(m);
  image(christmas(m) || (xm && nt) ? scene_xmas : nt ? scene_night : scene_day, 0, 0);
  bool shake = u.shakeAt && now - u.shakeAt < 9000;
  if (xm || shake) snow(now, shake ? 3.0f : 1.0f, shake ? 70 : 38);
  int h = m.minutes / 60;
  char b[80], a[24];
  const char *g = christmas(m) ? "Merry Christmas" : m.month == 1 && m.day == 1 && m.clock ? "Happy New Year" : !m.clock ? "Hello" : h < 5 ? "Good night" : h < 12 ? "Good morning" : h < 18 ? "Good afternoon" : "Good evening";
  snprintf(b, sizeof b, m.owner[0] ? "%s, %s" : "%s", g, m.owner);
  const Font &gf = width(f22, b) > 230 ? f16 : f22;
  textShadow(gf, 12, 7, 0xFFFFFF, b, 0, 250);
  int n = 0;
  b[0] = 0;
  if (!isnan(m.soc)) n = snprintf(b, sizeof b, "Battery %.0f %%", m.soc);
  for (int i = 0; i < m.nclim; i++)
    if (!m.clim[i].stale && !isnan(m.clim[i].t)) { snprintf(b + n, sizeof b - n, "%s%s inside", n ? "  \xC2\xB7  " : "", num(a, sizeof a, m.clim[i].t, 0, "\xC2\xB0")); break; }
  if (!b[0]) snprintf(b, sizeof b, "%s", m.title);
  textShadow(f13, 13, 36, 0xEAF1FC, b);
  if (m.alarm[0]) { card(8, 144, 304, 21, 0x3A1518, 8, 235); text(i20, 14, 145, BAD, IC_WARN); text(f13, 38, 146, INK, m.alarm, 0, 268); }
}
static void header(const char *icon, const char *name) { text(i20, 12, 6, MUTED, icon); text(f13, 38, 8, MUTED, name); }
static void battery(const Model &m) {
  char b[48];
  bool known = !isnan(m.soc);
  ring(78, 84, 60, 12, known ? m.soc : 0, known ? socColor(m.soc) : MUTED, 0x1F2630);
  if (known) {
    snprintf(b, sizeof b, "%.0f", m.soc);
    int w = width(f54, b);
    text(f54, 78 - (w + 15) / 2, 46, INK, b);
    text(f16, 78 - (w + 15) / 2 + w + 3, 56, SOFT, "%");
  } else text(f30, 78, 62, MUTED, "\xE2\x80\x93", 1);
  if (!isnan(m.volts)) text(f13, 78, 104, MUTED, num(b, sizeof b, m.volts, m.volts >= 100 ? 0 : 1, " V"), 1);
  if (!isnan(m.leftAh)) text(f13, 78, 143, MUTED, num(b, sizeof b, m.leftAh, 0, " Ah left"), 1);

  const char *verdict = "No battery";
  uint32_t vc = MUTED;
  if (known) {
    bool chg = m.amps > 0.5f;
    vc = socColor(m.soc);
    verdict = m.soc >= 97 ? "Full" : chg ? "Charging" : m.soc >= 70 ? "Plenty left" : m.soc >= 40 ? "Good" : m.soc >= 20 ? "Getting low" : "Charge soon";
    if (chg && m.soc < 97) vc = m.soc < 20 ? WARN : GOOD;
  }
  text(f22, 160, 10, vc, verdict, 0, 154);
  b[0] = 0;
  if (!known) snprintf(b, sizeof b, "Add it under Devices");
  else if (m.hoursLeft > 0 && m.amps < -0.2f) {
    if (m.hoursLeft < 1.5f) snprintf(b, sizeof b, "%.0f min at this use", m.hoursLeft * 60);
    else if (m.hoursLeft < 48) snprintf(b, sizeof b, "%.0f h at this use", m.hoursLeft);
    else snprintf(b, sizeof b, "%.0f days at this use", m.hoursLeft / 24);
  } else if (m.amps > 0.5f) snprintf(b, sizeof b, "Power is coming in");
  else snprintf(b, sizeof b, "Hardly any use");
  text(f13, 161, 40, SOFT, b, 0, 154);
  struct { const char *ic, *name; float v; int dec; const char *unit; uint32_t c; bool sign; } t[2] = {
    {IC_SOLAR, "Solar now", m.solarW, 0, " W", SUN, false}, {IC_BOLT, m.amps > 0.05f ? "Into battery" : "From battery", m.amps, 1, " A", m.amps > 0.05f ? GOOD : USE, true}};
  for (int i = 0; i < 2; i++) {
    int y = 64 + i * 50;
    card(158, y, 152, 44, CARD);
    bool on = !isnan(t[i].v) && fabsf(t[i].v) >= 0.05f;
    text(i28, 166, y + 7, on ? t[i].c : MUTED, t[i].ic);
    text(f22, 201, y + 1, on ? INK : MUTED, num(b, sizeof b, t[i].v, fabsf(t[i].v) >= 100 ? 0 : t[i].dec, t[i].unit, t[i].sign));
    text(f13, 202, y + 25, MUTED, t[i].name);
  }
}
static void dayPage(const Model &m) {
  char b[48];
  header(IC_SOLAR, "Sun and charging");
  if (!isnan(m.solarWh)) { num(b, sizeof b, m.solarWh, 0, " Wh today"); text(f13, 308, 8, SUN, b, 2); }
  const int X = 34, Y = 34, PW = 274, PH = 58;  // last 24 hours
  for (int p = 0; p <= 100; p += 50) { int y = Y + PH - PH * p / 100; fill(X, y, PW, 1, LINE); snprintf(b, sizeof b, "%d", p); text(f13, X - 5, y - 8, MUTED, b, 2); }
  int seen = 0, lo = 101;
  float px = 0, py = 0;
  bool have = false;
  for (int i = 0; i < 96; i++) {
    if (m.hist[i] < 0) { have = false; continue; }
    float x = X + PW * i / 95.0f, y = Y + PH - PH * m.hist[i] / 100.0f;
    int x0 = i * PW / 96, x1 = (i + 1) * PW / 96;
    fill(X + x0, y, x1 - x0, Y + PH - y, GOOD, 26);
    if (have) line(px, py, x, y, 2.4f, socColor(m.hist[i]));
    px = x; py = y; have = true; seen++;
    if (m.hist[i] < lo) lo = m.hist[i];
  }
  if (have) disc(px, py, 3.6f, INK);
  if (seen < 2) { card(X + 28, Y + 17, PW - 56, 24, BG, 6); text(f13, X + PW / 2, Y + 20, MUTED, m.clock ? "Battery line fills up over the day" : "Needs internet once, for the clock", 1); }
  text(f13, X, Y + PH + 3, MUTED, "24 h ago");
  text(f13, X + PW, Y + PH + 3, MUTED, "now", 2);
  if (seen > 4) { snprintf(b, sizeof b, "lowest %d %%", lo); text(f13, X + PW / 2, Y + PH + 3, MUTED, b, 1); }
  if (!m.nsrc) text(f13, 160, 134, MUTED, "No chargers added yet", 1);
  int n = m.nsrc < 4 ? m.nsrc : 4, cw = n > 2 ? 146 : 298;
  for (int i = 0; i < n; i++) {
    int x = n > 2 ? 11 + (i % 2) * 152 : 11, y = 113 + (n > 2 ? i / 2 : i) * 27;
    const auto &s = m.src[i];
    card(x, y, cw, 24, CARD, 7);
    bool on = !s.stale && s.w >= 1;
    disc(x + 12, y + 12, 3.5f, s.stale ? BAD : on ? SUN : MUTED);
    char v[24];
    if (s.stale) snprintf(v, sizeof v, "silent"); else if (!isnan(s.w)) num(v, sizeof v, s.w, 0, " W"); else snprintf(v, sizeof v, "%s", s.state);
    int w = width(f13, v);
    text(f13, x + cw - 9, y + 3, on ? INK : MUTED, v, 2);
    text(f13, x + 22, y + 3, SOFT, s.name, 0, cw - 40 - w);
  }
}
static void climate(const Model &m) {
  header(IC_THERMO, "Inside the van");
  if (!m.nclim) { text(f22, 160, 62, SOFT, "No thermometers yet", 1); text(f13, 160, 94, MUTED, "Add them on the web page, under Devices", 1); return; }
  int n = m.nclim < 4 ? m.nclim : 4, cols = n == 1 ? 1 : 2, rows = n > 2 ? 2 : 1, cw = cols == 1 ? 298 : 146, ch = rows == 1 ? 126 : 62;
  for (int i = 0; i < n; i++) {
    const auto &c = m.clim[i];
    int x = 11 + (i % cols) * 152, y = 34 + (i / cols) * 65;
    char b[24], h[24];
    card(x, y, cw, ch, CARD);
    uint32_t tc = c.stale || isnan(c.t) ? MUTED : c.t < 5 ? COLD : c.t < 16 ? 0x9CCBFF : c.t > 28 ? USE : INK;
    num(b, sizeof b, c.t, 1, "\xC2\xB0");
    num(h, sizeof h, c.h, 0, " %");
    uint32_t hc = c.stale || isnan(c.h) ? MUTED : c.h > 70 ? WARN : SOFT;
    if (rows == 1) {
      text(f16, x + 12, y + 8, SOFT, c.name, 0, cw - 24);
      text(f54, x + 10, y + 28, tc, b);
      text(i20, x + 11, y + 96, hc, IC_DROP);
      text(f16, x + 35, y + 96, hc, h);
      if (c.stale) text(f13, x + cw - 10, y + 98, BAD, "silent", 2);
      else if (!isnan(c.h) && c.h > 70) text(f13, x + cw - 10, y + 98, WARN, "humid", 2);
    } else {
      text(f13, x + 11, y + 6, SOFT, c.name, 0, cw - 20);
      text(f30, x + 10, y + 23, tc, b);
      text(f13, x + cw - 10, y + 36, c.stale ? BAD : hc, c.stale ? "silent" : h, 2);
    }
  }
}
static void hubPage(const Model &m) {
  char b[96];
  if (m.setup) {  // first start: how to get in
    text(f22, 12, 8, INK, "Let's connect");
    int s = m.qrSize ? 104 / m.qrSize : 0, q = s * m.qrSize;
    if (s) {
      card(320 - q - 24, 12, q + 14, q + 14, 0xFFFFFF, 6);
      for (int y = 0; y < m.qrSize; y++) for (int x = 0; x < m.qrSize; x++) if (m.qr[y * m.qrSize + x]) fill(320 - q - 17 + x * s, 19 + y * s, s, s, 0x000000);
      text(f13, 320 - q / 2 - 17, q + 28, MUTED, "scan to join", 1);
    }
    int w = 296 - q - 20;
    text(f13, 12, 40, MUTED, "1  Join this Wi-Fi", 0, w);
    text(f16, 26, 55, INK, m.apName, 0, w - 14);
    text(f13, 26, 74, SOFT, m.apPass, 0, w - 14);
    text(f13, 12, 97, MUTED, "2  Open 192.168.4.1", 0, w);
    snprintf(b, sizeof b, "admin / %s", m.admin);
    text(f13, 26, 113, SOFT, b, 0, w + 6);
    text(f13, 12, 146, m.demo ? SUN : MUTED, m.demo ? "Sample values are on" : "Hold a button to see sample values");
    return;
  }
  header(IC_WIFI, m.title);
  struct { const char *ic; uint32_t c; char a[48], s[72]; } r[3] = {};
  r[0].ic = m.online ? IC_WIFI : IC_NOWIFI; r[0].c = m.online ? GOOD : WARN;
  snprintf(r[0].a, sizeof r[0].a, "%s", m.online ? m.net : "No Wi-Fi right now");
  if (m.online) snprintf(r[0].s, sizeof r[0].s, "van-hub.local   %s", m.ip);
  else if (m.hotspot) snprintf(r[0].s, sizeof r[0].s, "Join %s, open 192.168.4.1", m.apName);
  else snprintf(r[0].s, sizeof r[0].s, "Trying again");
  r[1].ic = IC_BATTERY; r[1].c = m.bleOff ? BAD : m.nlost ? WARN : m.ndev ? GOOD : MUTED;
  if (m.bleOff) snprintf(r[1].a, sizeof r[1].a, "Bluetooth is off");
  else if (!m.ndev) snprintf(r[1].a, sizeof r[1].a, "No devices added");
  else snprintf(r[1].a, sizeof r[1].a, "%d device%s", m.ndev, m.ndev == 1 ? "" : "s");
  if (m.bleOff) snprintf(r[1].s, sizeof r[1].s, "Safe mode after crashes: restart the hub");
  else if (!m.ndev) snprintf(r[1].s, sizeof r[1].s, "%d heard nearby, see Devices", m.heard);
  else if (m.nlost) snprintf(r[1].s, sizeof r[1].s, "%d of them silent right now", m.nlost);
  else snprintf(r[1].s, sizeof r[1].s, "All of them are talking");
  r[2].ic = IC_CLOCK; r[2].c = SOFT;
  if (m.clock) snprintf(r[2].a, sizeof r[2].a, "%02d:%02d", m.minutes / 60, m.minutes % 60); else snprintf(r[2].a, sizeof r[2].a, "Clock not set");
  if (m.upMin < 120) snprintf(b, sizeof b, "%u min", (unsigned)m.upMin); else if (m.upMin < 2880) snprintf(b, sizeof b, "%u h", (unsigned)(m.upMin / 60)); else snprintf(b, sizeof b, "%u days", (unsigned)(m.upMin / 1440));
  snprintf(r[2].s, sizeof r[2].s, "Firmware %s, on for %.30s", m.fw, b);
  for (int i = 0; i < 3; i++) {
    int y = 32 + i * 45;
    card(11, y, 298, 41, CARD);
    text(i28, 19, y + 5, r[i].c, r[i].ic);
    text(f16, 56, y + 2, INK, r[i].a, 0, 245);
    text(f13, 56, y + 21, MUTED, r[i].s, 0, 245);
  }
}

static void present(Ui &u, const Model &m, uint32_t now) {
  float t = u.openAt ? (now - u.openAt) / 1000.0f : 0, up = t < 0.15f ? 0 : (t - 0.15f) * (t - 0.15f) * 420;
  fill(0, 0, UI_W, UI_H, 0x0E2430);
  for (int r = 120; r > 20; r -= 10) disc(160, 104, r, 0x1D4A57, 22);
  int wob = u.openAt ? 0 : (int)roundf(2.0f * sinf(now / 90.0f) * (now % 3200 < 500 ? 1 : 0));
  image(gift_box, 102 + wob, 98);
  if (u.openAt) for (int i = 0; i < 60; i++) {  // confetti
    float a = i * 2.399f, v = 60 + i * 37 % 110, x = 160 + cosf(a) * v * t * 1.3f, y = 100 - fabsf(sinf(a)) * v * t * 2.2f + 150 * t * t;
    static const uint32_t C[] = {SUN, GOOD, COLD, 0xFF8AD1, BAD};
    if (t > 0.1f) card(x, y, 4 + i % 3, 3, C[i % 5], 1);
  }
  image(gift_lid, 95 + wob + (int)(t * 50), 50 - (int)up);
  if (u.openAt) return;
  char b[48];
  snprintf(b, sizeof b, m.owner[0] ? "For %s" : "A present for you", m.owner);
  text(f22, 160, 6, INK, b, 1, 300);
  text(f13, 160, 32, 0x9FC6CC, "Press a button to open it", 1);
}

static void page(uint8_t p, const Ui &u, const Model &m, uint32_t now) {
  if (p != PG_HOME) fill(0, 0, UI_W, UI_H, BG);
  switch (p) {
    case PG_HOME: home(m, u, now); break;
    case PG_BATTERY: battery(m); break;
    case PG_DAY: dayPage(m); break;
    case PG_CLIMATE: climate(m); break;
    default: hubPage(m);
  }
}
void uiGo(Ui &u, int step, uint32_t now) {
  u.prev = u.page;
  u.page = (u.page + PG_COUNT + step) % PG_COUNT;
  u.dir = step < 0 ? -1 : 1;
  u.slideAt = now ? now : 1;
}
static const uint32_t SLIDE = 260, OPEN = 1700;
bool uiAnimated(const Ui &u, const Model &m, uint32_t now) {
  if (u.dim) return false;
  if (u.gift || (u.slideAt && now - u.slideAt < SLIDE + 80)) return true;
  return u.page == PG_HOME && (festive(m) || (u.shakeAt && now - u.shakeAt < 9200));
}
void uiDraw(uint16_t *fb, Ui &u, const Model &m, uint32_t now) {
  F = fb;
  OX = 0;
  if (u.progress >= 0) {
    char b[24];
    fill(0, 0, UI_W, UI_H, BG);
    text(f22, 160, 40, INK, "Updating", 1);
    card(40, 82, 240, 14, CARD, 7);
    if (u.progress > 5) card(40, 82, 240 * u.progress / 100, 14, GOOD, 7);
    snprintf(b, sizeof b, "%d %%", u.progress);
    text(f16, 160, 106, SOFT, b, 1);
    text(f13, 160, 136, MUTED, "Please leave the power on", 1);
    return;
  }
  if (u.gift && u.openAt && now - u.openAt > OPEN) { u.gift = false; u.openAt = 0; }
  if (u.gift) { present(u, m, now); return; }
  if (u.dim) {  // standby: one quiet number
    char b[24];
    fill(0, 0, UI_W, UI_H, 0);
    if (!isnan(m.soc)) { snprintf(b, sizeof b, "%.0f", m.soc); int w = width(f54, b); text(f54, 152 - w / 2, 42, socColor(m.soc), b); text(f16, 156 + w / 2, 52, MUTED, "%"); }
    else if (m.clock) { snprintf(b, sizeof b, "%02d:%02d", m.minutes / 60, m.minutes % 60); text(f54, 160, 42, SOFT, b, 1); }
    if (m.alarm[0]) text(f13, 160, 116, BAD, m.alarm, 1, 290);
    if (m.demo) text(f13, 312, 4, SUN, "SAMPLE", 2);
    return;
  }
  float k = u.slideAt ? (now - u.slideAt) / (float)SLIDE : 1;
  if (k < 1) {
    k = 1 - (1 - k) * (1 - k) * (1 - k);
    int d = UI_W * k;
    OX = -u.dir * d; page(u.prev, u, m, now);
    OX = u.dir * (UI_W - d);
  }
  page(u.page, u, m, now);
  OX = 0;
  bool tag = m.demo && u.page != PG_HUB;  // sample values are always marked
  if (tag) { card(130, 153, 60, 16, 0x3A2F10, 5); text(f13, 160, 152, SUN, "SAMPLE", 1); }
  if (u.note[0]) { int w = width(f13, u.note) + 24; card(160 - w / 2, 70, w, 28, 0x2A323E, 9); text(f13, 160, 75, INK, u.note, 1); }
  else if (!(u.page == PG_HUB && m.setup) && !tag) for (int i = 0; i < PG_COUNT; i++) disc(160 + (i - 2) * 10, 166, 1.8f, i == u.page ? 0xFFFFFF : MUTED, i == u.page ? 255 : 130);
}
