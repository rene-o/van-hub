#pragma once
// Pure decoders, no Arduino code, so tests/test_decode.cpp can run them on a computer.
// The includer provides aesBlock() (AES-128, one block, encrypt).
//   Victron:  "Instant Readout" broadcasts (listen only, one key per device from VictronConnect)
//   Xiaomi:   LYWSD03MMC and friends: MiBeacon (encrypted or not), ATC1441, pvvx, BTHome v2 (unencrypted)
//   Renogy:   Modbus frames as sent through BT-1/BT-2 or built-in Bluetooth (read requests only)
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void aesBlock(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);

// ---------- one device's current values ----------
struct Val {
  const char *key, *unit;
  float v;
  uint8_t dec;
};
struct Vals {
  static const int MAX = 20;
  Val a[MAX];
  int n = 0;
  char state[28] = "";
  char alarm[40] = "";
  void set(const char *key, const char *unit, float v, uint8_t dec) {
    for (int i = 0; i < n; i++)
      if (!strcmp(a[i].key, key)) { a[i].v = v; return; }
    if (n < MAX) a[n++] = {key, unit, v, dec};
  }
  float get(const char *key) const {
    for (int i = 0; i < n; i++)
      if (!strcmp(a[i].key, key)) return a[i].v;
    return NAN;
  }
};

// ---------- helpers ----------
inline uint16_t le16(const uint8_t *p) { return p[0] | p[1] << 8; }
inline uint16_t be16(const uint8_t *p) { return p[0] << 8 | p[1]; }
inline uint32_t be32(const uint8_t *p) { return (uint32_t)be16(p) << 16 | be16(p + 2); }
inline int hexNib(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
// Reads exactly n bytes of hex; ':' '-' and spaces are ignored. False if anything else is in there.
inline bool hexBytes(const char *s, uint8_t *out, int n) {
  int k = 0;
  for (; *s; s++) {
    if (*s == ':' || *s == '-' || *s == ' ') continue;
    int h = hexNib(*s);
    if (h < 0 || k >= 2 * n) return false;
    if (k & 1) out[k / 2] |= h;
    else out[k / 2] = h << 4;
    k++;
  }
  return k == 2 * n;
}

struct Bits {  // little-endian bit stream, as Victron packs its records
  const uint8_t *d;
  int len, pos = 0;
  Bits(const uint8_t *data, int bytes) : d(data), len(bytes * 8) {}
  bool has(int n) const { return pos + n <= len; }
  uint32_t u(int n) {
    uint32_t v = 0;
    for (int i = 0; i < n && pos < len; i++, pos++) v |= (uint32_t)((d[pos >> 3] >> (pos & 7)) & 1) << i;
    return v;
  }
  int32_t s(int n) {
    uint32_t v = u(n);
    return (v & (1UL << (n - 1))) ? (int32_t)(v | ~((1UL << n) - 1)) : (int32_t)v;
  }
};

// ---------- Victron ----------
inline bool victronIs(const uint8_t *p, int n) { return n >= 10 && p[0] == 0x10; }  // p: after company id 0x02E1
inline uint8_t victronType(const uint8_t *p) { return p[4]; }
inline const char *victronTypeName(uint8_t t) {
  switch (t) {
    case 0x01: return "solar charger";
    case 0x02: return "battery monitor";
    case 0x03: return "inverter";
    case 0x04: return "DC-DC charger";
    case 0x05: return "smart lithium battery";
    case 0x06: return "inverter RS";
    case 0x08: return "AC charger";
    case 0x09: return "battery protect";
    case 0x0A: return "Lynx smart BMS";
    case 0x0B: return "Multi RS";
    case 0x0C: return "VE.Bus (MultiPlus/Quattro)";
    case 0x0D: return "DC energy meter";
    case 0x0F: return "Orion XS";
  }
  return "Victron device";
}
inline const char *victronState(uint8_t s) {
  switch (s) {
    case 0: return "off";
    case 1: return "low power";
    case 2: return "fault";
    case 3: return "bulk";
    case 4: return "absorption";
    case 5: return "float";
    case 6: return "storage";
    case 7: return "equalize";
    case 9: return "inverting";
    case 11: return "power supply";
    case 245: return "starting";
    case 246: return "repeated absorption";
    case 247: return "recondition";
    case 248: return "battery safe";
    case 249: return "active";
    case 252: return "external control";
  }
  return "";
}

enum DecodeResult { DEC_OK = 0, DEC_WRONG_KEY = 1, DEC_UNSUPPORTED = 2, DEC_SHORT = 3, DEC_NEEDS_KEY = 4 };

inline void vState(Vals &o, uint32_t s) { snprintf(o.state, sizeof o.state, "%s", s == 0xFF ? "" : victronState(s)); }
inline void vError(Vals &o, uint32_t e) {
  if (e && e != 0xFF) snprintf(o.alarm, sizeof o.alarm, "error %u", (unsigned)e);
  else o.alarm[0] = 0;
}
inline void vAlarm(Vals &o, uint32_t a) {
  static const char *names[] = {"low voltage", "high voltage", "low charge", "low starter voltage", "high starter voltage",
                                "low temperature", "high temperature", "mid voltage", "overload", "DC ripple",
                                "low AC out", "high AC out", "short circuit", "BMS lockout"};
  o.alarm[0] = 0;
  for (int i = 0; i < 14; i++)
    if (a & (1u << i)) { snprintf(o.alarm, sizeof o.alarm, "%s", names[i]); return; }
}
inline void vAux(Vals &o, uint32_t aux, uint32_t mode) {
  if (mode == 0 && aux != 0x7FFF) o.set("starter_v", "V", (int16_t)aux / 100.0f, 2);
  else if (mode == 1 && aux != 0xFFFF) o.set("mid_v", "V", aux / 100.0f, 2);
  else if (mode == 2 && aux != 0xFFFF) o.set("temp_c", "°C", aux / 100.0f - 273.15f, 1);
}

inline DecodeResult victronPlain(uint8_t type, const uint8_t *d, int n, Vals &o) {
  Bits b(d, n);
  uint32_t u;
  int32_t s;
  o.n = 0;  // each broadcast is a full record: a value it no longer reports must disappear
  switch (type) {
    case 0x01:  // solar charger
      if (n < 12) return DEC_SHORT;
      vState(o, b.u(8));
      vError(o, b.u(8));
      if ((s = b.s(16)) != 0x7FFF) o.set("battery_v", "V", s / 100.0f, 2);
      if ((s = b.s(16)) != 0x7FFF) o.set("battery_a", "A", s / 10.0f, 1);
      if ((u = b.u(16)) != 0xFFFF) o.set("yield_wh", "Wh", u * 10.0f, 0);
      if ((u = b.u(16)) != 0xFFFF) o.set("solar_w", "W", u, 0);
      if (b.has(9) && (u = b.u(9)) != 0x1FF) o.set("load_a", "A", u / 10.0f, 1);
      return DEC_OK;
    case 0x02: {  // battery monitor
      if (n < 15) return DEC_SHORT;
      uint32_t ttg = b.u(16);
      int32_t v = b.s(16);
      uint32_t al = b.u(16), aux = b.u(16), mode = b.u(2);
      int32_t a = b.s(22);
      uint32_t ah = b.u(20), soc = b.u(10);
      if (soc != 0x3FF) o.set("soc", "%", soc / 10.0f, 1);
      if (v != 0x7FFF) o.set("battery_v", "V", v / 100.0f, 2);
      if (a != -1 && a != 0x1FFFFF) o.set("battery_a", "A", a / 1000.0f, 2);
      if (ah != 0xFFFFF) o.set("used_ah", "Ah", ah / 10.0f, 1);
      if (ttg != 0xFFFF) o.set("time_left_h", "h", ttg / 60.0f, 1);
      vAux(o, aux, mode);
      vAlarm(o, al);
      return DEC_OK;
    }
    case 0x03:  // inverter
      if (n < 11) return DEC_SHORT;
      vState(o, b.u(8));
      vAlarm(o, b.u(16));
      if ((s = b.s(16)) != 0x7FFF) o.set("battery_v", "V", s / 100.0f, 2);
      if ((u = b.u(16)) != 0xFFFF) o.set("ac_va", "VA", u, 0);
      if ((u = b.u(15)) != 0x7FFF) o.set("ac_v", "V", u / 100.0f, 1);
      if ((u = b.u(11)) != 0x7FF) o.set("ac_a", "A", u / 10.0f, 1);
      return DEC_OK;
    case 0x04:  // DC-DC converter (Orion Smart / Orion-Tr Smart)
      if (n < 6) return DEC_SHORT;
      vState(o, b.u(8));
      vError(o, b.u(8));
      if ((u = b.u(16)) != 0xFFFF) o.set("input_v", "V", u / 100.0f, 2);
      if ((s = b.s(16)) != 0x7FFF) o.set("output_v", "V", s / 100.0f, 2);
      return DEC_OK;
    case 0x05: {  // smart lithium
      if (n < 16) return DEC_SHORT;
      uint32_t flags = b.u(32), err = b.u(16);
      (void)flags;
      static const char *ck[] = {"cell1_v", "cell2_v", "cell3_v", "cell4_v", "cell5_v", "cell6_v", "cell7_v", "cell8_v"};
      uint32_t c[8];
      for (auto &x : c) x = b.u(7);
      if ((u = b.u(12)) != 0xFFF) o.set("battery_v", "V", u / 100.0f, 2);
      b.u(4);  // balancer state
      if ((u = b.u(7)) != 0x7F) o.set("temp_c", "°C", (float)u - 40, 0);
      for (int i = 0; i < 8; i++)
        if (c[i] != 0x7F) o.set(ck[i], "V", 2.60f + c[i] / 100.0f, 2);
      if (err) snprintf(o.alarm, sizeof o.alarm, "error flags 0x%04X", (unsigned)err);
      else o.alarm[0] = 0;
      return DEC_OK;
    }
    case 0x08: {  // AC charger
      if (n < 13) return DEC_SHORT;
      vState(o, b.u(8));
      vError(o, b.u(8));
      static const char *vk[] = {"battery_v", "output2_v", "output3_v"}, *ak[] = {"battery_a", "output2_a", "output3_a"};
      for (int i = 0; i < 3; i++) {
        if ((u = b.u(13)) != 0x1FFF) o.set(vk[i], "V", u / 100.0f, 2);
        if ((u = b.u(11)) != 0x7FF) o.set(ak[i], "A", u / 10.0f, 1);
      }
      if ((u = b.u(7)) != 0x7F) o.set("temp_c", "°C", (float)u - 40, 0);
      if ((u = b.u(9)) != 0x1FF) o.set("ac_a", "A", u / 10.0f, 1);
      return DEC_OK;
    }
    case 0x09: {  // smart battery protect
      if (n < 11) return DEC_SHORT;
      vState(o, b.u(8));
      uint32_t out = b.u(8), err = b.u(8), al = b.u(16);
      b.u(16);  // warnings
      if ((s = b.s(16)) != 0x7FFF) o.set("input_v", "V", s / 100.0f, 2);
      if ((u = b.u(16)) != 0xFFFF) o.set("output_v", "V", u / 100.0f, 2);
      if (out != 0xFF) o.set("output_on", "", out == 1, 0);
      vAlarm(o, al);
      if (!o.alarm[0]) vError(o, err);
      return DEC_OK;
    }
    case 0x0A: {  // Lynx smart BMS
      if (n < 16) return DEC_SHORT;
      uint32_t err = b.u(8), ttg = b.u(16);
      int32_t v = b.s(16), a = b.s(16);
      b.u(16);
      b.u(18);  // io status, warnings/alarms
      uint32_t soc = b.u(10), ah = b.u(20), t = b.u(7);
      if (soc != 0x3FF) o.set("soc", "%", soc / 10.0f, 1);
      if (v != 0x7FFF) o.set("battery_v", "V", v / 100.0f, 2);
      if (a != 0x7FFF) o.set("battery_a", "A", a / 10.0f, 1);
      if (ah != 0xFFFFF) o.set("used_ah", "Ah", ah / 10.0f, 1);
      if (ttg != 0xFFFF) o.set("time_left_h", "h", ttg / 60.0f, 1);
      if (t != 0x7F) o.set("temp_c", "°C", (float)t - 40, 0);
      vError(o, err);
      return DEC_OK;
    }
    case 0x0C: {  // VE.Bus
      if (n < 13) return DEC_SHORT;
      vState(o, b.u(8));
      vError(o, b.u(8));
      int32_t a = b.s(16);
      uint32_t v = b.u(14), in = b.u(2);
      int32_t pin = b.s(19), pout = b.s(19);
      b.u(2);
      uint32_t t = b.u(7), soc = b.u(7);
      if (soc != 0x7F) o.set("soc", "%", soc, 0);
      if (v != 0x3FFF) o.set("battery_v", "V", v / 100.0f, 2);
      if (a != 0x7FFF) o.set("battery_a", "A", a / 10.0f, 1);
      if (in != 3) o.set("shore_on", "", in != 2, 0);
      if (pin != 0x3FFFF) o.set("ac_in_w", "W", pin, 0);
      if (pout != 0x3FFFF) o.set("ac_out_w", "W", pout, 0);
      if (t != 0x7F) o.set("temp_c", "°C", (float)t - 40, 0);
      return DEC_OK;
    }
    case 0x0D: {  // DC energy meter
      if (n < 11) return DEC_SHORT;
      b.u(16);
      int32_t v = b.s(16);
      uint32_t al = b.u(16), aux = b.u(16), mode = b.u(2);
      int32_t a = b.s(22);
      if (v != 0x7FFF) o.set("battery_v", "V", v / 100.0f, 2);
      if (a != -1 && a != 0x1FFFFF) o.set("current_a", "A", a / 1000.0f, 2);
      vAux(o, aux, mode);
      vAlarm(o, al);
      return DEC_OK;
    }
    case 0x0F:  // Orion XS (layout reverse-engineered by the community, not published by Victron)
      if (n < 10) return DEC_SHORT;
      vState(o, b.u(8));
      vError(o, b.u(8));
      if ((u = b.u(16)) != 0xFFFF) o.set("output_v", "V", u / 100.0f, 2);
      if ((u = b.u(16)) != 0xFFFF) o.set("output_a", "A", u / 10.0f, 1);
      if ((u = b.u(16)) != 0xFFFF) o.set("input_v", "V", u / 100.0f, 2);
      if ((u = b.u(16)) != 0xFFFF) o.set("input_a", "A", u / 10.0f, 1);
      return DEC_OK;
  }
  return DEC_UNSUPPORTED;
}

inline DecodeResult victronDecode(const uint8_t *p, int n, const uint8_t key[16], Vals &o) {
  if (!victronIs(p, n)) return DEC_SHORT;
  if (p[7] != key[0]) return DEC_WRONG_KEY;  // Victron repeats the key's first byte in clear as a check
  uint8_t ctr[16] = {p[5], p[6]}, ks[16], plain[32];
  int len = n - 8;
  if (len > (int)sizeof plain) len = sizeof plain;
  for (int i = 0; i < len; i++) {
    if (i % 16 == 0) {
      aesBlock(key, ctr, ks);
      for (int k = 0; k < 16 && ++ctr[k] == 0; k++) {}
    }
    plain[i] = p[8 + i] ^ ks[i % 16];
  }
  return victronPlain(p[4], plain, len, o);
}

// ---------- Xiaomi and compatible thermometers ----------
inline bool ccmDecrypt(const uint8_t key[16], const uint8_t nonce[12], uint8_t aad, const uint8_t *ct, int n,
                       const uint8_t tag[4], uint8_t *out) {  // AES-CCM, 12-byte nonce, 4-byte tag, 1-byte AAD
  uint8_t a[16], ks[16], mac[16];
  a[0] = 2;
  memcpy(a + 1, nonce, 12);
  a[13] = a[14] = 0;
  for (int i = 0; i < n; i++) {
    if (i % 16 == 0) { a[15] = i / 16 + 1; aesBlock(key, a, ks); }
    out[i] = ct[i] ^ ks[i % 16];
  }
  uint8_t b[16] = {0x4A};
  memcpy(b + 1, nonce, 12);
  b[15] = n;
  aesBlock(key, b, mac);
  memset(b, 0, 16);
  b[1] = 1;
  b[2] = aad;
  for (int i = 0; i < 16; i++) b[i] ^= mac[i];
  aesBlock(key, b, mac);
  for (int i = 0; i < n; i += 16) {
    for (int k = 0; k < 16; k++) b[k] = mac[k] ^ (i + k < n ? out[i + k] : 0);
    aesBlock(key, b, mac);
  }
  a[15] = 0;
  aesBlock(key, a, ks);
  uint8_t diff = 0;
  for (int i = 0; i < 4; i++) diff |= (mac[i] ^ ks[i]) ^ tag[i];
  return diff == 0;
}

inline void setTemp(Vals &o, float c) { if (c > -60 && c < 100) o.set("temp_c", "°C", c, 1); }
inline void setHum(Vals &o, float h) { if (h >= 0 && h <= 100) o.set("humidity", "%", h, 0); }
inline void setBat(Vals &o, int p) { if (p >= 0 && p <= 100) o.set("sensor_batt", "%", p, 0); }

// Service data of UUID 0xFE95. `last` is the previous packet counter (-1 at start), to skip repeats.
inline DecodeResult mibeacon(const uint8_t *d, int n, const uint8_t *key, int &last, Vals &o) {
  if (n < 5) return DEC_SHORT;
  bool enc = d[0] & 0x08, mac = d[0] & 0x10, cap = d[0] & 0x20, obj = d[0] & 0x40;
  if (!obj) return DEC_SHORT;  // only an "I am here" packet
  if (d[4] == last) return DEC_OK;
  int p = 5 + (mac ? 6 : 0);
  if (cap) {
    if (n <= p) return DEC_SHORT;
    p += (d[p] & 0x20) ? 2 : 1;
  }
  uint8_t plain[32];
  const uint8_t *q = d + p;
  int len = n - p;
  if (enc) {
    if (!key) return DEC_NEEDS_KEY;
    len -= 7;
    if (!mac || len < 4 || len > (int)sizeof plain) return DEC_SHORT;
    uint8_t nonce[12];
    memcpy(nonce, d + 5, 6);
    memcpy(nonce + 6, d + 2, 3);
    memcpy(nonce + 9, d + n - 7, 3);
    if (!ccmDecrypt(key, nonce, 0x11, q, len, d + n - 4, plain)) return DEC_WRONG_KEY;
    q = plain;
  }
  last = d[4];
  while (len >= 3) {
    uint16_t id = le16(q);
    int sz = q[2];
    const uint8_t *x = q + 3;
    if (sz + 3 > len) break;
    float f = NAN;
    if (sz == 4) memcpy(&f, x, 4);
    if (id == 0x1004 && sz == 2) setTemp(o, (int16_t)le16(x) / 10.0f);
    else if (id == 0x1006 && sz == 2) setHum(o, le16(x) / 10.0f);
    else if (id == 0x100D && sz == 4) { setTemp(o, (int16_t)le16(x) / 10.0f); setHum(o, le16(x + 2) / 10.0f); }
    else if ((id == 0x100A || id == 0x4803) && sz == 1) setBat(o, x[0]);
    else if (id == 0x4C01 && sz == 4) setTemp(o, f);
    else if (id == 0x4C02 && sz == 1) setHum(o, x[0]);
    else if (id == 0x4C08 && sz == 4) setHum(o, f);
    q += 3 + sz;
    len -= 3 + sz;
  }
  return DEC_OK;
}

inline DecodeResult atcBeacon(const uint8_t *d, int n, Vals &o) {  // service data of UUID 0x181A (custom firmware)
  if (n == 13) {  // ATC1441, big endian
    setTemp(o, (int16_t)be16(d + 6) / 10.0f);
    setHum(o, d[8]);
    setBat(o, d[9]);
    return DEC_OK;
  }
  if (n == 15) {  // pvvx, little endian
    setTemp(o, (int16_t)le16(d + 6) / 100.0f);
    setHum(o, le16(d + 8) / 100.0f);
    setBat(o, d[12]);
    return DEC_OK;
  }
  return DEC_UNSUPPORTED;  // e.g. the encrypted variants
}

inline DecodeResult bthome(const uint8_t *d, int n, Vals &o) {  // service data of UUID 0xFCD2
  if (n < 2) return DEC_SHORT;
  if (d[0] & 1) return DEC_UNSUPPORTED;  // encrypted
  for (int i = 1; i < n;) {
    uint8_t id = d[i++];
    int sz = id == 0x00 || id == 0x01 || id == 0x2E || id == 0x10 || id == 0x11 ? 1 : id == 0x02 || id == 0x03 || id == 0x0C || id == 0x45 ? 2 : 0;
    if (!sz || i + sz > n) break;  // unknown object: its length is unknown too, stop here
    if (id == 0x01) setBat(o, d[i]);
    else if (id == 0x02) setTemp(o, (int16_t)le16(d + i) / 100.0f);
    else if (id == 0x45) setTemp(o, (int16_t)le16(d + i) / 10.0f);
    else if (id == 0x03) setHum(o, le16(d + i) / 100.0f);
    else if (id == 0x2E) setHum(o, d[i]);
    i += sz;
  }
  return DEC_OK;
}

// ---------- Renogy (Modbus RTU over Bluetooth) ----------
inline uint16_t crc16(const uint8_t *d, int n) {
  uint16_t c = 0xFFFF;
  while (n--) {
    c ^= *d++;
    for (int i = 0; i < 8; i++) c = c & 1 ? (c >> 1) ^ 0xA001 : c >> 1;
  }
  return c;
}
// The only request this firmware can build is function 3 (read). There is no write function on purpose.
inline void renogyRead(uint8_t id, uint16_t reg, uint16_t words, uint8_t out[8]) {
  out[0] = id; out[1] = 3;
  out[2] = reg >> 8; out[3] = reg;
  out[4] = words >> 8; out[5] = words;
  uint16_t c = crc16(out, 6);
  out[6] = c; out[7] = c >> 8;
}
inline bool renogyFrameOk(const uint8_t *d, int n, uint16_t words) {
  return n == words * 2 + 5 && d[1] == 3 && d[2] == words * 2 && crc16(d, n - 2) == le16(d + n - 2);
}
inline float renTemp(uint8_t b) { return b & 0x80 ? -(float)(b & 0x7F) : (float)b; }

enum RenKind { REN_CTRL = 0, REN_DCDC = 1, REN_BATT = 2, REN_INV = 3 };
struct RenSection { uint16_t reg, words; };
inline int renogySections(RenKind k, const RenSection *&s) {
  static const RenSection ctrl[] = {{0x0100, 34}}, dcdc[] = {{0x0100, 30}, {0x0120, 3}},
                          batt[] = {{5042, 6}, {5000, 17}, {5017, 17}}, inv[] = {{4000, 10}, {4327, 7}, {4408, 6}};
  switch (k) {
    case REN_CTRL: s = ctrl; return 1;
    case REN_DCDC: s = dcdc; return 2;
    case REN_BATT: s = batt; return 3;
    case REN_INV: s = inv; return 3;
  }
  return 0;
}
inline const char *renCharge(uint8_t s) {
  static const char *n[] = {"not charging", "charging", "MPPT", "equalizing", "boost", "float", "current limited", "", "direct from alternator"};
  return s < 9 ? n[s] : "";
}
// w: register words (big endian bytes) of a checked frame
inline void renogyParse(RenKind k, uint16_t reg, const uint8_t *w, Vals &o) {
  auto r = [&](int i) { return be16(w + 2 * i); };
  auto s16 = [&](int i) { return (int16_t)be16(w + 2 * i); };
  if ((k == REN_CTRL || k == REN_DCDC) && reg == 0x0100) {
    o.set("soc_estimate", "%", r(0), 0);  // from voltage only: a shunt is the better source
    o.set("battery_v", "V", r(1) / 10.0f, 1);
    o.set("battery_a", "A", r(2) / 100.0f, 2);
    o.set("solar_w", "W", r(9), 0);
    o.set("solar_v", "V", r(7) / 10.0f, 1);
    o.set("solar_a", "A", r(8) / 100.0f, 2);
    if (k == REN_CTRL) {
      o.set("load_w", "W", r(6), 0);
      o.set("load_a", "A", r(5) / 100.0f, 2);
      snprintf(o.state, sizeof o.state, "%s", renCharge(w[65]));
    } else {
      o.set("alternator_w", "W", r(6), 0);
      o.set("alternator_v", "V", r(4) / 10.0f, 1);
      o.set("alternator_a", "A", r(5) / 100.0f, 2);
    }
    o.set("yield_wh", "Wh", r(19), 0);
    o.set("unit_temp_c", "°C", renTemp(w[6]), 0);
    o.set("temp_c", "°C", renTemp(w[7]), 0);
  } else if (k == REN_DCDC && reg == 0x0120) {
    snprintf(o.state, sizeof o.state, "%s", renCharge(w[1]));
    uint32_t f = (uint32_t)r(1) << 16 | r(2);
    if (f) snprintf(o.alarm, sizeof o.alarm, "fault bits 0x%08lX", (unsigned long)f);
    else o.alarm[0] = 0;
  } else if (k == REN_BATT && reg == 5042) {
    float left = be32(w + 4) / 1000.0f, cap = be32(w + 8) / 1000.0f;
    if (cap > 0) o.set("soc", "%", 100 * left / cap, 1);
    o.set("battery_v", "V", r(1) / 10.0f, 1);
    o.set("battery_a", "A", s16(0) / 100.0f, 2);
    o.set("left_ah", "Ah", left, 1);
    o.set("capacity_ah", "Ah", cap, 0);
  } else if (k == REN_BATT && reg == 5000) {
    float lo = 99, hi = 0;
    for (int i = 0; i < r(0) && i < 16; i++) { float v = r(1 + i) / 10.0f; lo = fminf(lo, v); hi = fmaxf(hi, v); }
    if (hi > 0) { o.set("cell_min_v", "V", lo, 1); o.set("cell_max_v", "V", hi, 1); }
  } else if (k == REN_BATT && reg == 5017) {
    if (r(0) > 0 && r(0) <= 16) o.set("temp_c", "°C", s16(1) / 10.0f, 1);
  } else if (k == REN_INV && reg == 4000) {
    o.set("ac_v", "V", r(2) / 10.0f, 1);
    o.set("ac_a", "A", r(3) / 100.0f, 2);
    o.set("ac_hz", "Hz", r(4) / 100.0f, 1);
    o.set("battery_v", "V", r(5) / 10.0f, 1);
    o.set("temp_c", "°C", r(6) / 10.0f, 1);
    o.set("shore_v", "V", r(0) / 10.0f, 1);
  } else if (k == REN_INV && reg == 4327) {
    o.set("battery_a", "A", s16(1) / 10.0f, 1);
    o.set("solar_w", "W", r(4), 0);
  } else if (k == REN_INV && reg == 4408) {
    o.set("ac_out_w", "W", r(1), 0);
    o.set("load_pct", "%", r(5), 0);
  }
}
// Renogy Smart Shunt 300: sends frames by itself. Community-decoded, not tested by us yet.
inline bool renogyShunt(const uint8_t *d, int n, Vals &o) {
  if (n < 68 || d[1] != 0x57) return false;
  int32_t ma = (int32_t)((uint32_t)d[21] << 24 | (uint32_t)d[22] << 16 | (uint32_t)d[23] << 8) >> 8;
  o.set("soc", "%", be16(d + 34) / 10.0f, 1);
  o.set("battery_v", "V", ((uint32_t)d[25] << 16 | be16(d + 26)) / 1000.0f, 2);
  o.set("battery_a", "A", ma / 1000.0f, 2);
  o.set("starter_v", "V", be16(d + 30) / 1000.0f, 2);
  o.set("temp_c", "°C", (int16_t)be16(d + 66) / 10.0f, 1);
  return true;
}
