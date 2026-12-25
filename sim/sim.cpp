// Draws every page of the screen as pictures: sim/run.sh  -> sim/out/*.ppm and sheet.png
#include "../firmware/van_hub/ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
static uint16_t fb[UI_W * UI_H];
static std::string dir;
static void shot(const char *n) {
  FILE *f = fopen((dir + "/" + n + ".ppm").c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
  for (uint16_t p : fb) { uint8_t c[3] = {(uint8_t)((p >> 11) * 255 / 31), (uint8_t)((p >> 5 & 63) * 255 / 63), (uint8_t)((p & 31) * 255 / 31)}; fwrite(c, 1, 3, f); }
  fclose(f);
}
int main(int, char **v) {
  dir = v[1];
  Ui u; Model m;
  auto page = [&](int p, const char *n, uint32_t t = 5000) { u.page = p; u.slideAt = 0; uiDraw(fb, u, m, t); shot(n); };
  strcpy(m.title, "Van hub"); strcpy(m.fw, "0.2.0"); strcpy(m.apName, "VanHub-0000"); strcpy(m.apPass, "samplepass12"); strcpy(m.admin, "samplepass34"); m.setup = true;
  uint8_t qr[29 * 29]; for (int i = 0; i < 29 * 29; i++) qr[i] = (i * 2654435761u >> 13) & 1; m.qr = qr; m.qrSize = 29;
  u.gift = true; uiDraw(fb, u, m, 100); shot("00_gift"); u.openAt = 100; uiDraw(fb, u, m, 700); shot("01_opening"); u.gift = false; u.openAt = 0;
  page(PG_HUB, "02_setup"); page(PG_BATTERY, "03_battery_empty"); page(PG_DAY, "04_day_empty"); page(PG_CLIMATE, "05_climate_empty");
  m.setup = false; m.clock = true; m.minutes = 14 * 60 + 5; m.day = 3; m.month = 6; strcpy(m.owner, "Anna"); m.online = true; strcpy(m.net, "Van Wi-Fi"); strcpy(m.ip, "192.168.1.50"); m.ndev = 6; m.upMin = 3000;
  m.soc = 78; m.amps = 8.4; m.volts = 13.4; m.leftAh = 156; m.solarW = 212; m.solarWh = 840; m.nsrc = 3; m.nclim = 2;
  m.src[0] = {"Roof solar", "bulk", 142, false}; m.src[1] = {"Solar blanket", "bulk", 70, false}; m.src[2] = {"Alternator charger", "off", NAN, false};
  m.clim[0] = {"Living area", 21.4, 48, false}; m.clim[1] = {"Łóżko", 18.9, 74, false};
  for (int i = 0; i < 96; i++) m.hist[i] = 62 + 18 * sin(i / 96.0 * 6.28 + 2.4) + i / 24;
  page(PG_HOME, "10_home_day"); page(PG_BATTERY, "11_battery"); page(PG_DAY, "12_day"); page(PG_CLIMATE, "13_climate"); page(PG_HUB, "14_hub");
  m.minutes = 20 * 60; m.month = 12; m.day = 25; page(PG_HOME, "20_home_xmas"); m.month = 11;
  m.soc = 17; m.amps = -12.6; m.leftAh = 34; m.hoursLeft = 2.7; m.solarW = 0; strcpy(m.alarm, "Battery low: 17 %"); page(PG_HOME, "21_home_alarm"); page(PG_BATTERY, "22_battery_low");
  m.nclim = 4; m.clim[2] = {"Fridge compartment", 4.1, 60, false}; m.clim[3] = {"Garage", 9.8, 66, true}; m.nsrc = 2; m.demo = true; page(PG_CLIMATE, "23_climate4"); page(PG_DAY, "24_day2");
  m.demo = false; u.dim = true; uiDraw(fb, u, m, 0); shot("30_standby"); u.dim = false; u.progress = 43; uiDraw(fb, u, m, 0); shot("31_update"); u.progress = -1;
  u.page = PG_BATTERY; uiGo(u, 1, 1000); uiDraw(fb, u, m, 1080); shot("32_slide");
}
