#pragma once
// Bluetooth side: listens to broadcasts (Victron, thermometers) and visits Renogy devices to READ their registers.
// Nothing here can change a setting on any device: no pairing, no write requests except the Modbus "read" question.
#include <NimBLEDevice.h>
#include <mbedtls/aes.h>
#include "decode.h"

void aesBlock(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]) {
  mbedtls_aes_context c;
  mbedtls_aes_init(&c);
  mbedtls_aes_setkey_enc(&c, key, 128);
  mbedtls_aes_crypt_ecb(&c, MBEDTLS_AES_ENCRYPT, in, out);
  mbedtls_aes_free(&c);
}

enum Kind : uint8_t { K_VICTRON, K_THERMO, K_REN_CTRL, K_REN_DCDC, K_REN_BATT, K_REN_INV, K_REN_SHUNT, K_COUNT, K_OTHER = 255 };
static const char *KIND_ID[] = {"victron", "thermometer", "renogy-controller", "renogy-dcdc", "renogy-battery", "renogy-inverter", "renogy-shunt"};
static bool isRenogy(uint8_t k) { return k >= K_REN_CTRL && k <= K_REN_SHUNT; }
static int kindFrom(const String &s) {
  for (int i = 0; i < K_COUNT; i++) if (s == KIND_ID[i]) return i;
  return -1;
}

// ---------- configured devices (NVS namespace "dev") ----------
struct Dev {
  bool used = false, hasKey = false;
  uint8_t mac[6] = {0}, key[16] = {0};
  uint8_t kind = 0, mbid = 255, vtype = 0;
  char name[32] = "";
  Vals vals;
  uint32_t okMs = 0, tryMs = 0, frames = 0, bad = 0;
  int rssi = 0, last = -1;
  char note[64] = "not heard yet";
};
static const int MAX_DEV = 16;
static Dev devs[MAX_DEV];
struct Seen {
  uint8_t mac[6] = {0}, type = 0, kind = K_OTHER;
  int rssi = 0;
  uint32_t ms = 0;
  char name[24] = "", what[32] = "";
};
static const int MAX_SEEN = 40;
static Seen seen[MAX_SEEN];
static SemaphoreHandle_t devMux;
#define DEV_LOCK() xSemaphoreTake(devMux, portMAX_DELAY)
#define DEV_UNLOCK() xSemaphoreGive(devMux)
volatile bool scanWanted = false;  // web page or console asked for a search with names
volatile bool bleOn = false;

String macStr(const uint8_t *m) {
  char b[18];
  snprintf(b, sizeof b, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  return b;
}

void devStore(int i) {
  char k[6];
  snprintf(k, sizeof k, "d%d", i);
  prefs.begin("dev", false);
  if (!devs[i].used) prefs.remove(k);
  else {
    String hex;
    if (devs[i].hasKey) for (uint8_t b : devs[i].key) { char h[3]; snprintf(h, sizeof h, "%02x", b); hex += h; }
    prefs.putString(k, macStr(devs[i].mac) + "|" + KIND_ID[devs[i].kind] + "|" + devs[i].mbid + "|" + hex + "|" + devs[i].name);
  }
  prefs.end();
}

// Checks and stores one device. idx -1 = new. key "" keeps the old one. Returns "" or the reason it was refused.
String devPut(int idx, const String &mac, const String &kind, int mbid, const String &key, String name, bool store = true) {
  Dev d;
  int k = kindFrom(kind);
  if (k < 0) return "unknown device type";
  if (!hexBytes(mac.c_str(), d.mac, 6)) return "the address must look like A1:B2:C3:D4:E5:F6";
  if (mbid < 1 || mbid > 255) return "the Modbus ID must be 1-255";
  name.replace("|", " ");
  name.trim();
  if (!name.length()) name = String(KIND_ID[k]) + " " + macStr(d.mac).substring(12);
  if (key.length()) {
    if (!hexBytes(key.c_str(), d.key, 16)) return "the key must be 32 characters, 0-9 and a-f";
    d.hasKey = true;
  }
  d.used = true;
  d.kind = k;
  d.mbid = mbid;
  strlcpy(d.name, name.c_str(), sizeof d.name);
  DEV_LOCK();
  String err;
  for (int i = 0; i < MAX_DEV; i++)
    if (i != idx && devs[i].used && !memcmp(devs[i].mac, d.mac, 6) && devs[i].mbid == d.mbid && devs[i].kind == d.kind) err = "this device is already in the list";
  if (idx < 0) for (int i = 0; i < MAX_DEV && idx < 0; i++) if (!devs[i].used) idx = i;
  if (idx < 0 || idx >= MAX_DEV) err = "the list is full (16 devices)";
  if (!err.length()) {
    if (!key.length() && devs[idx].used && devs[idx].hasKey && !memcmp(devs[idx].mac, d.mac, 6)) {
      memcpy(d.key, devs[idx].key, 16);
      d.hasKey = true;
    }
    devs[idx] = d;
  }
  DEV_UNLOCK();
  if (!err.length() && store) devStore(idx);
  return err;
}
bool devDelete(int i) {
  if (i < 0 || i >= MAX_DEV || !devs[i].used) return false;
  DEV_LOCK();
  devs[i] = Dev();
  DEV_UNLOCK();
  devStore(i);
  return true;
}
void devLoad() {
  devMux = xSemaphoreCreateMutex();
  String rows[MAX_DEV];
  prefs.begin("dev", false);
  for (int i = 0; i < MAX_DEV; i++) {
    char k[6];
    snprintf(k, sizeof k, "d%d", i);
    if (prefs.isKey(k)) rows[i] = prefs.getString(k, "");
  }
  prefs.end();
  for (int i = 0; i < MAX_DEV; i++) {
    int a = rows[i].indexOf('|'), b = rows[i].indexOf('|', a + 1), c = rows[i].indexOf('|', b + 1), d = rows[i].indexOf('|', c + 1);
    if (a < 0 || b < 0 || c < 0 || d < 0) continue;
    String e = devPut(i, rows[i].substring(0, a), rows[i].substring(a + 1, b), rows[i].substring(b + 1, c).toInt(),
                      rows[i].substring(c + 1, d), rows[i].substring(d + 1), false);
    if (e.length()) logMsg("device %d not loaded: %s", i, e.c_str());
  }
}

// ---------- broadcasts ----------
static void noteResult(Dev &d, DecodeResult r, int rssi) {  // call with devMux held
  d.rssi = rssi;
  const char *n = "";
  switch (r) {
    case DEC_OK: d.okMs = stamp(); d.frames++; break;
    case DEC_WRONG_KEY: d.bad++; n = "heard, but the key is wrong"; break;
    case DEC_NEEDS_KEY: n = "heard, needs its key"; break;
    case DEC_UNSUPPORTED: n = "heard, but this data format is not supported yet"; break;
    case DEC_SHORT: return;
  }
  strlcpy(d.note, n, sizeof d.note);
}

class ScanCb : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *a) override {
    uint8_t mac[6];
    for (int i = 0; i < 6; i++) mac[i] = a->getAddress().getVal()[5 - i];
    std::string name = a->getName(), vic, mi, atc, bth;
    for (int i = 0; i < a->getManufacturerDataCount(); i++) {
      std::string m = a->getManufacturerData(i);
      if (m.size() >= 3 && (uint8_t)m[0] == 0xE1 && (uint8_t)m[1] == 0x02) vic = m.substr(2);
    }
    if (a->haveServiceData()) {
      mi = a->getServiceData(NimBLEUUID((uint16_t)0xFE95));
      atc = a->getServiceData(NimBLEUUID((uint16_t)0x181A));
      bth = a->getServiceData(NimBLEUUID((uint16_t)0xFCD2));
    }
#define U8(x) reinterpret_cast<const uint8_t *>((x).data())
    uint8_t kind = K_OTHER;
    const char *what = "";
    auto starts = [&](const char *p) { return name.rfind(p, 0) == 0; };
    if (vic.size()) {
      kind = K_VICTRON;
      what = victronIs(U8(vic), vic.size()) ? victronTypeName(victronType(U8(vic))) : "Victron, Instant Readout off?";
    } else if (mi.size() || atc.size() || bth.size()) { kind = K_THERMO; what = mi.size() ? "Xiaomi device" : "thermometer"; }
    else if (starts("BT-TH")) { kind = K_REN_CTRL; what = "Renogy Bluetooth module"; }
    else if (starts("RNGRBP")) { kind = K_REN_BATT; what = "Renogy battery"; }
    else if (starts("RNGRIU") || starts("BTRIC")) { kind = K_REN_INV; what = "Renogy inverter"; }
    else if (starts("RTMShunt")) { kind = K_REN_SHUNT; what = "Renogy shunt"; }

    DEV_LOCK();
    int slot = -1, worst = -1;
    for (int i = 0; i < MAX_SEEN; i++) {
      if (seen[i].ms && !memcmp(seen[i].mac, mac, 6)) { slot = i; break; }
      auto rank = [](const Seen &s) { return !s.ms ? 0xFFFFFFFFu : (s.kind == K_OTHER ? 0x7FFFFFu : 0u) + ageS(s.ms); };
      if (worst < 0 || rank(seen[i]) > rank(seen[worst])) worst = i;
    }
    if (slot < 0 && (kind != K_OTHER || name.size())) {  // unnamed strangers are not worth a place
      slot = worst;
      seen[slot] = Seen();
      memcpy(seen[slot].mac, mac, 6);
    }
    if (slot >= 0) {
      Seen &s = seen[slot];
      s.ms = stamp();
      s.rssi = a->getRSSI();
      s.type = a->getAddressType();
      if (kind != K_OTHER) { s.kind = kind; if (kind != K_VICTRON || !s.what[0] || victronIs(U8(vic), vic.size())) strlcpy(s.what, what, sizeof s.what); }
      if (name.size()) {
        strlcpy(s.name, name.c_str(), sizeof s.name);
        for (char *c = s.name; *c; c++) if ((uint8_t)*c < 0x20) *c = ' ';
      }
    }
    for (auto &d : devs) {
      if (!d.used || memcmp(d.mac, mac, 6)) continue;
      if (d.kind == K_VICTRON && vic.size()) {
        if (!victronIs(U8(vic), vic.size())) { if (!d.vtype) strlcpy(d.note, "heard, but Instant Readout is off", sizeof d.note); continue; }
        d.vtype = victronType(U8(vic));
        noteResult(d, d.hasKey ? victronDecode(U8(vic), vic.size(), d.key, d.vals) : DEC_NEEDS_KEY, a->getRSSI());
      } else if (d.kind == K_THERMO) {
        if (mi.size()) noteResult(d, mibeacon(U8(mi), mi.size(), d.hasKey ? d.key : nullptr, d.last, d.vals), a->getRSSI());
        if (atc.size()) noteResult(d, atcBeacon(U8(atc), atc.size(), d.vals), a->getRSSI());
        if (bth.size()) noteResult(d, bthome(U8(bth), bth.size(), d.vals), a->getRSSI());
      } else if (isRenogy(d.kind)) d.rssi = a->getRSSI();
    }
    DEV_UNLOCK();
  }
};
static ScanCb scanCb;

static void scanStart(bool active) {
  NimBLEScan *s = NimBLEDevice::getScan();
  s->stop();
  s->setActiveScan(active);  // active also asks for names, but costs the sensors' coin cells: only while searching
  s->setInterval(100);
  s->setWindow(50);  // half the radio time; Wi-Fi keeps the rest
  s->start(0, false, true);
}

// ---------- Renogy visits ----------
static uint8_t rxBuf[256];
static volatile int rxLen = 0;
static portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;
static void onNotify(NimBLERemoteCharacteristic *, uint8_t *d, size_t n, bool) {
  portENTER_CRITICAL(&rxMux);
  if (rxLen + n <= sizeof rxBuf) { memcpy(rxBuf + rxLen, d, n); rxLen = rxLen + n; }
  portEXIT_CRITICAL(&rxMux);
}
static int rxTake(uint8_t *out) {
  portENTER_CRITICAL(&rxMux);
  int n = rxLen;
  memcpy(out, rxBuf, n);
  portEXIT_CRITICAL(&rxMux);
  return n;
}
static void rxClear() {
  portENTER_CRITICAL(&rxMux);
  rxLen = 0;
  portEXIT_CRITICAL(&rxMux);
}

static const char *renogyVisit(NimBLEClient *c, const Dev &d, Vals &v) {  // returns nullptr when fine
  uint8_t f[sizeof rxBuf];
  if (d.kind == K_REN_SHUNT) {
    NimBLERemoteCharacteristic *nt = nullptr;
    for (auto *s : c->getServices(true)) if (!nt) nt = s->getCharacteristic(NimBLEUUID((uint16_t)0xC411));
    if (!nt) return "connected, but it does not look like a Renogy shunt";
    rxClear();
    if (!nt->subscribe(true, onNotify)) return "could not subscribe";
    for (int i = 0; i < 100; i++) {  // it talks by itself; frames may start in the middle
      vTaskDelay(pdMS_TO_TICKS(100));
      int n = rxTake(f);
      if (renogyShunt(f, n, v)) return nullptr;
      if (n >= 68) rxClear();
    }
    return "connected, but no readable data";
  }
  NimBLERemoteService *ws = c->getService(NimBLEUUID((uint16_t)0xFFD0)), *ns = c->getService(NimBLEUUID((uint16_t)0xFFF0));
  NimBLERemoteCharacteristic *wr = ws ? ws->getCharacteristic(NimBLEUUID((uint16_t)0xFFD1)) : nullptr;
  NimBLERemoteCharacteristic *nt = ns ? ns->getCharacteristic(NimBLEUUID((uint16_t)0xFFF1)) : nullptr;
  if (!wr || !nt) return "connected, but it does not look like a Renogy module";
  if (!nt->subscribe(true, onNotify)) return "could not subscribe";
  const RenSection *sec;
  int count = renogySections((RenKind)(d.kind - K_REN_CTRL), sec), good = 0;
  bool answered = false;
  for (int i = 0; i < count && c->isConnected(); i++) {
    uint8_t q[8];
    renogyRead(d.mbid, sec[i].reg, sec[i].words, q);
    rxClear();
    if (!wr->writeValue(q, sizeof q, !wr->canWriteNoResponse())) continue;
    int want = sec[i].words * 2 + 5, n = 0;
    for (int t = 0; t < 60 && n < want; t++) {
      vTaskDelay(pdMS_TO_TICKS(50));
      n = rxTake(f);
      if (n >= 5 && (f[1] & 0x80)) break;  // "I don't know this register"
    }
    answered |= n > 0;
    if (renogyFrameOk(f, n, sec[i].words)) {
      renogyParse((RenKind)(d.kind - K_REN_CTRL), sec[i].reg, f + 3, v);
      good++;
    } else logMsg("renogy %s: register %u, %d bytes, no valid answer", d.name, sec[i].reg, n);
    vTaskDelay(pdMS_TO_TICKS(200));
  }
  if (good) return nullptr;
  return answered ? "answers, but not as this type: try another type or Modbus ID" : "connected, but no answer: check the Modbus ID";
}

static void renogyPoll(int i) {
  DEV_LOCK();
  Dev d = devs[i];
  int type = -1;
  for (auto &s : seen) if (s.ms && !memcmp(s.mac, d.mac, 6)) type = s.type;
  DEV_UNLOCK();
  const char *err = nullptr;
  if (type < 0) err = "not heard yet (out of range, or its app is connected)";
  Vals v;
  if (!err) {
    NimBLEDevice::getScan()->stop();
    NimBLEClient *c = NimBLEDevice::createClient();
    if (c) {
      c->setConnectTimeout(8000);
      uint8_t le[6];
      for (int k = 0; k < 6; k++) le[k] = d.mac[5 - k];
      if (!c->connect(NimBLEAddress(le, type))) err = "could not connect (is the Renogy app connected to it?)";
      else {
        err = renogyVisit(c, d, v);
        c->disconnect();
        for (int k = 0; k < 40 && c->isConnected(); k++) vTaskDelay(pdMS_TO_TICKS(50));
      }
      NimBLEDevice::deleteClient(c);
    } else err = "out of Bluetooth connections";
  }
  DEV_LOCK();
  if (devs[i].used && !memcmp(devs[i].mac, d.mac, 6) && devs[i].kind == d.kind && devs[i].mbid == d.mbid) {
    if (!err) { devs[i].vals = v; devs[i].okMs = stamp(); devs[i].frames++; }
    else devs[i].bad++;
    strlcpy(devs[i].note, err ? err : "", sizeof devs[i].note);
  }
  DEV_UNLOCK();
}

// ---------- history rows for the Google Sheet ----------
uint32_t staleAfterMs(const Dev &d) {
  return d.kind == K_THERMO ? 1800000UL : isRenogy(d.kind) ? cfg.pollSec * 3000UL + 60000UL : 180000UL;
}
void historyRows() {
  for (int i = 0; i < MAX_DEV; i++) {
    DEV_LOCK();
    Dev d = devs[i];
    DEV_UNLOCK();
    if (!d.used || !d.okMs || passed(d.okMs, staleAfterMs(d)) || !d.vals.n) continue;
    String r = rowStart(d.kind == K_THERMO ? "climate" : "power");
    r += ",\"name\":\"" + jsonEsc(d.name) + "\",\"type\":\"" + (d.kind == K_VICTRON ? victronTypeName(d.vtype) : KIND_ID[d.kind]) + "\"";
    if (d.vals.state[0]) r += ",\"state\":\"" + jsonEsc(d.vals.state) + "\"";
    if (d.vals.alarm[0]) r += ",\"alarm\":\"" + jsonEsc(d.vals.alarm) + "\"";
    for (int k = 0; k < d.vals.n; k++) r += String(",\"") + d.vals.a[k].key + "\":" + String(d.vals.a[k].v, (unsigned)d.vals.a[k].dec);
    qPush(r + "}");
  }
}

void bleTask(void *) {
  NimBLEDevice::init("");
  NimBLEDevice::setMTU(247);
  NimBLEScan *s = NimBLEDevice::getScan();
  s->setScanCallbacks(&scanCb, true);
  s->setMaxResults(0);
  s->setDuplicateFilter(0);
  bool active = true;  // look for names during the first minutes
  uint32_t activeAt = millis(), lastLog = millis();
  scanStart(active);
  bleOn = true;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(500));
    uint32_t now = millis();
    if (scanWanted) { scanWanted = false; activeAt = stamp(); active = true; scanStart(true); }
    if (active && passed(activeAt, 120000)) { active = false; scanStart(false); }
    bool visited = false;
    for (int i = 0; i < MAX_DEV; i++) {
      DEV_LOCK();
      bool due = devs[i].used && isRenogy(devs[i].kind) && ((!devs[i].tryMs && now > 15000) || (devs[i].tryMs && passed(devs[i].tryMs, cfg.pollSec * 1000UL)));
      if (due) devs[i].tryMs = stamp();
      DEV_UNLOCK();
      if (due) { renogyPoll(i); visited = true; }
    }
    if (visited || !NimBLEDevice::getScan()->isScanning()) scanStart(active);
    if (cfg.gsUrl.length() && passed(lastLog, cfg.logMin * 60000UL)) { lastLog = stamp(); historyRows(); }
  }
}

// ---------- one summary of the whole van, for the screen and the top of the web page ----------
struct Summary {
  float soc = NAN, amps = NAN, volts = NAN, leftAh = NAN, hoursLeft = NAN, solarW = NAN, solarWh = NAN;
  int ndev = 0, nlost = 0, heard = 0;
  char alarm[72] = "";
};
static float addTo(float sum, float v) { return isnan(v) ? sum : isnan(sum) ? v : sum + v; }
Summary summarize() {
  Summary s;
  int best = 0;  // battery source: 3 = shunt / battery monitor / BMS, 2 = Renogy batteries added up, 1 = inverter's estimate
  float cap = 0, left = 0;
  char low[72] = "";
  DEV_LOCK();
  for (auto &d : devs) {
    if (!d.used) continue;
    s.ndev++;
    if (!d.okMs || passed(d.okMs, staleAfterMs(d))) { s.nlost++; continue; }
    const Vals &v = d.vals;
    if (v.alarm[0] && !s.alarm[0]) snprintf(s.alarm, sizeof s.alarm, "%s: %s", d.name, v.alarm);
    s.solarW = addTo(s.solarW, v.get("solar_w"));
    s.solarWh = addTo(s.solarWh, v.get("yield_wh"));
    if (d.kind == K_THERMO && v.get("temp_c") < 2 && !low[0]) snprintf(low, sizeof low, "Cold: %s %.0f \xC2\xB0" "C", d.name, v.get("temp_c"));
    float soc = v.get("soc");
    if (isnan(soc)) continue;
    int rank = d.kind == K_REN_BATT ? 2 : d.kind == K_VICTRON && d.vtype == 0x0C ? 1 : 3;
    if (rank < best || (rank == best && rank != 2)) continue;
    if (rank > best) { s.amps = s.volts = s.leftAh = s.hoursLeft = NAN; cap = left = 0; best = rank; }
    if (rank == 2) {  // several batteries side by side count as one
      cap += v.get("capacity_ah");
      left += v.get("left_ah");
      s.soc = cap > 0 ? 100 * left / cap : soc;
      s.leftAh = left;
      s.amps = addTo(s.amps, v.get("battery_a"));
    } else {
      s.soc = soc;
      s.amps = v.get("battery_a");
      s.hoursLeft = v.get("time_left_h");
      float used = v.get("used_ah");
      if (used > 2 && soc < 95) s.leftAh = used * soc / (100 - soc);  // follows from what was used and what is left in %
    }
    s.volts = v.get("battery_v");
  }
  for (auto &x : seen) if (x.ms && x.kind != K_OTHER && !passed(x.ms, 300000)) s.heard++;
  DEV_UNLOCK();
  if (isnan(s.hoursLeft) && s.amps < -0.2f && s.leftAh > 0) s.hoursLeft = s.leftAh / -s.amps;
  if (!s.alarm[0] && s.soc < 20) snprintf(s.alarm, sizeof s.alarm, "Battery low: %.0f %%", s.soc);
  if (!s.alarm[0]) strlcpy(s.alarm, low, sizeof s.alarm);
  return s;
}
String summaryJson() {
  Summary s = summarize();
  auto n = [](float v, int dec) { return isnan(v) ? String("null") : String(v, (unsigned)dec); };
  return "{\"soc\":" + n(s.soc, 1) + ",\"amps\":" + n(s.amps, 2) + ",\"volts\":" + n(s.volts, 2) + ",\"left_ah\":" + n(s.leftAh, 0) + ",\"hours_left\":" +
         n(s.hoursLeft, 1) + ",\"solar_w\":" + n(s.solarW, 0) + ",\"solar_wh\":" + n(s.solarWh, 0) + ",\"alarm\":\"" + jsonEsc(s.alarm) + "\"}";
}

// Battery % per quarter of an hour for the last day; kept over a restart
static int8_t hist[96];
static uint32_t histSlot = 0;
void histLoop() {
  static uint32_t last = 0, saved = 0;
  if (last && !passed(last, 5000)) return;
  if (!last) {
    memset(hist, -1, sizeof hist);
    prefs.begin("hist", false);
    if (prefs.getBytesLength("h") == sizeof hist) { prefs.getBytes("h", hist, sizeof hist); histSlot = prefs.getUInt("s", 0); }
    prefs.end();
  }
  last = stamp();
  uint32_t slot = nowEpoch() / 900;
  if (!slot) return;
  if (slot != histSlot) {
    uint32_t n = slot > histSlot ? slot - histSlot : 96;
    if (n >= 96) memset(hist, -1, sizeof hist);
    else { memmove(hist, hist + n, 96 - n); memset(hist + 96 - n, -1, n); }
    histSlot = slot;
  }
  float soc = summarize().soc;
  if (!isnan(soc)) hist[95] = (int8_t)lroundf(soc);
  if ((!saved || passed(saved, 3600000)) && hist[95] >= 0) {
    saved = stamp();
    prefs.begin("hist", false);
    prefs.putBytes("h", hist, sizeof hist);
    prefs.putUInt("s", histSlot);
    prefs.end();
  }
}

// ---------- JSON for the web page ----------
String devicesJson() {
  String j = "[";
  for (int i = 0; i < MAX_DEV; i++) {
    DEV_LOCK();
    Dev d = devs[i];
    DEV_UNLOCK();
    if (!d.used) continue;
    if (j.length() > 1) j += ",";
    j += "{\"i\":" + String(i) + ",\"name\":\"" + jsonEsc(d.name) + "\",\"kind\":\"" + KIND_ID[d.kind] + "\",\"what\":\"" +
         (d.kind == K_VICTRON ? (d.vtype ? victronTypeName(d.vtype) : "Victron") : d.kind == K_THERMO ? "thermometer" : KIND_ID[d.kind]) +
         "\",\"mac\":\"" + macStr(d.mac) + "\",\"mbid\":" + d.mbid + ",\"key\":" + (d.hasKey ? "true" : "false") + ",\"rssi\":" + d.rssi +
         ",\"age\":" + (d.okMs ? String(ageS(d.okMs)) : String("null")) + ",\"stale\":" +
         (!d.okMs || passed(d.okMs, staleAfterMs(d)) ? "true" : "false") + ",\"ok\":" + d.frames + ",\"bad\":" + d.bad + ",\"note\":\"" +
         jsonEsc(d.note) + "\",\"state\":\"" + jsonEsc(d.vals.state) + "\",\"alarm\":\"" + jsonEsc(d.vals.alarm) + "\",\"v\":{";
    for (int k = 0; k < d.vals.n; k++) {
      const Val &v = d.vals.a[k];
      j += String(k ? ",\"" : "\"") + v.key + "\":[" + String(v.v, (unsigned)v.dec) + ",\"" + v.unit + "\"]";
    }
    j += "}}";
  }
  return j + "]";
}
String seenJson() {
  String j = "[";
  for (int i = 0; i < MAX_SEEN; i++) {
    DEV_LOCK();
    Seen s = seen[i];
    DEV_UNLOCK();
    if (!s.ms || passed(s.ms, 900000)) continue;
    if (j.length() > 1) j += ",";
    j += "{\"mac\":\"" + macStr(s.mac) + "\",\"kind\":\"" + (s.kind < K_COUNT ? KIND_ID[s.kind] : "") + "\",\"what\":\"" + jsonEsc(s.what) +
         "\",\"name\":\"" + jsonEsc(s.name) + "\",\"rssi\":" + s.rssi + ",\"age\":" + ageS(s.ms) + "}";
  }
  return j + "]";
}

// Known-answer check of the decoders on the chip itself (public sample data)
bool selfTest() {
  uint8_t d[32], k[16];
  Vals v, x;
  int last = -1;
  hexBytes("100289a302b040af925d09a4d89aa0128bdef48c6298a9", d, 23);
  hexBytes("aff4d0995b7d1e176c0c33ecb9e70dcd", k, 16);
  bool a = victronDecode(d, 23, k, v) == DEC_OK && fabsf(v.get("battery_v") - 12.53f) < 0.01f && v.get("soc") == 50;
  hexBytes("58585b0550f4830238c1a495ef58763c26000097e2abb5", d, 23);
  hexBytes("e9ea895fac7cca6d30532432a516f3a8", k, 16);
  bool b = mibeacon(d, 23, k, last, x) == DEC_OK && fabsf(x.get("humidity") - 46.7f) < 0.1f;
  logMsg("selftest: victron %s, xiaomi %s", a ? "ok" : "FAILED", b ? "ok" : "FAILED");
  return a && b;
}
