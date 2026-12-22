// Runs the decoders on a computer:  tests/run.sh   (needs g++ and OpenSSL headers)
// Victron and Xiaomi samples are the public test data of the victron-ble and xiaomi-ble projects.
#include <openssl/evp.h>
#include <stdlib.h>
#include "../firmware/van_hub/decode.h"

void aesBlock(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]) {
  EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
  int n;
  EVP_EncryptInit_ex(c, EVP_aes_128_ecb(), nullptr, key, nullptr);
  EVP_CIPHER_CTX_set_padding(c, 0);
  EVP_EncryptUpdate(c, out, &n, in, 16);
  EVP_CIPHER_CTX_free(c);
}
static int bad = 0, good = 0;
static void near_(const char *what, float got, float want) {
  bool ok = isnan(want) ? isnan(got) : fabsf(got - want) < 0.006f;
  ok ? good++ : bad++;
  if (!ok) printf("FAIL %s: got %g, want %g\n", what, got, want);
}
static void is(const char *what, bool ok) { ok ? good++ : bad++; if (!ok) printf("FAIL %s\n", what); }
static int hx(const char *s, uint8_t *b) { int n = strlen(s) / 2; hexBytes(s, b, n); return n; }
static Vals vic(const char *hex, const char *key, DecodeResult want = DEC_OK) {
  uint8_t d[64], k[16]; int n = hx(hex, d); hx(key, k);
  Vals v; is(hex, victronDecode(d, n, k, v) == want);
  return v;
}
static Vals plain(uint8_t t, const char *hex) { uint8_t d[64]; int n = hx(hex, d); Vals v; is(hex, victronPlain(t, d, n, v) == DEC_OK); return v; }

int main() {
  Vals v = vic("100242a0016207adceb37b605d7e0ee21b24df5c", "adeccb947395801a4dd45a2eaa44bf17");
  is("mppt state", !strcmp(v.state, "absorption"));
  near_("mppt V", v.get("battery_v"), 13.88); near_("mppt A", v.get("battery_a"), 1.4);
  near_("mppt yield", v.get("yield_wh"), 30); near_("mppt W", v.get("solar_w"), 19); near_("mppt load", v.get("load_a"), 0);
  v = plain(1, "0300fb09650032000901ffff31bc45ad");
  near_("mppt100 V", v.get("battery_v"), 25.55); near_("mppt100 W", v.get("solar_w"), 265); near_("no load output", v.get("load_a"), NAN);

  v = vic("100289a302b040af925d09a4d89aa0128bdef48c6298a9", "aff4d0995b7d1e176c0c33ecb9e70dcd");
  near_("shunt soc", v.get("soc"), 50); near_("shunt V", v.get("battery_v"), 12.53); near_("shunt A", v.get("battery_a"), 0);
  near_("shunt Ah", v.get("used_ah"), 50); near_("shunt ttg", v.get("time_left_h"), NAN); is("shunt alarm", !v.alarm[0]);
  near_("starter", plain(2, "ffffe6040000feff000000000080feac").get("starter_v"), -0.02);
  near_("aux temp", plain(2, "ffffe6040000ffff020000000080fede").get("temp_c"), NAN);
  vic("100289a302b040af925d09a4d89aa0128bdef48c6298a9", "00f4d0995b7d1e176c0c33ecb9e70dcd", DEC_WRONG_KEY);

  v = vic("1000c0a304121d64ca8d442b90bbdf6a8cba", "64ba49f1a8562e45197a8e1fe50d7658");
  near_("orion in", v.get("input_v"), 13.15); near_("orion out", v.get("output_v"), NAN); is("orion off", !strcmp(v.state, "off"));

  v = vic("100030a308f926c1b5170a0d2280335bf12d5ed083", "c129cf8f75c3fe5a1655b481e205fb7d");
  near_("ip22 V", v.get("battery_v"), 13.49); near_("ip22 A", v.get("battery_a"), 0.4); near_("ip22 T", v.get("temp_c"), 21);

  v = vic("100380270c1252dad26f0b8eb39162074d140df410", "da3f5fa2860cb1cf86ba7a6d1d16b9dd");
  near_("multi V", v.get("battery_v"), 14.45); near_("multi A", v.get("battery_a"), 23.2); near_("multi in", v.get("ac_in_w"), 1459);
  near_("multi out", v.get("ac_out_w"), 1046); near_("multi T", v.get("temp_c"), 32); near_("shore", v.get("shore_on"), 1);
  v = vic("100380270ce1b2dabd34912a6ecec963899227a220", "da3f5fa2860cb1cf86ba7a6d1d16b9dd");
  near_("inverting A", v.get("battery_a"), -5.9); near_("no shore", v.get("shore_on"), 0); is("inverting", !strcmp(v.state, "inverting"));

  v = vic("1080b0a3093523fadedea38b1af8bcbde91ca8b6dbb60e", "fac570d66380b797a5b7543758be00e4");
  near_("bp in", v.get("input_v"), 13.07); near_("bp out", v.get("output_v"), 13.07); near_("bp on", v.get("output_on"), 1);

  v = vic("100289a30d787fafde83ccec982199fd815286", "aff4d0995b7d1e176c0c33ecb9e70dcd");
  near_("meter V", v.get("battery_v"), 12.52); near_("meter starter", v.get("starter_v"), -0.01);

  // Xiaomi: encrypted humidity, plain temperature + humidity, custom firmwares, wrong and missing key
  uint8_t d[64], k[16]; int last = -1; Vals x;
  int n = hx("58585b0550f4830238c1a495ef58763c26000097e2abb5", d);
  hx("e9ea895fac7cca6d30532432a516f3a8", k);
  is("mi enc", mibeacon(d, n, k, last, x) == DEC_OK); near_("mi hum", x.get("humidity"), 46.7);  // xiaomi-ble cuts the decimals and expects 46
  k[3] ^= 1; last = -1; is("mi wrong key", mibeacon(d, n, k, last, x) == DEC_WRONG_KEY);
  is("mi no key", mibeacon(d, n, nullptr, last, x) == DEC_NEEDS_KEY);
  Vals y; last = -1; n = hx("50305b05034c94b438c1a40d10041001ea01", d);
  is("mi plain", mibeacon(d, n, nullptr, last, y) == DEC_OK); near_("mi T", y.get("temp_c"), 27.2); near_("mi H", y.get("humidity"), 49);
  Vals a; n = hx("a4c138000001ffce32550bb80a", d); is("atc", atcBeacon(d, n, a) == DEC_OK);
  near_("atc T", a.get("temp_c"), -5); near_("atc H", a.get("humidity"), 50); near_("atc bat", a.get("sensor_batt"), 85);
  Vals p; n = hx("01000038c1a4c4098813b80b550a00", d); is("pvvx", atcBeacon(d, n, p) == DEC_OK);
  near_("pvvx T", p.get("temp_c"), 25); near_("pvvx H", p.get("humidity"), 50); near_("pvvx bat", p.get("sensor_batt"), 85);
  Vals h; n = hx("40000101550262090388130c1e0c", d); is("bthome", bthome(d, n, h) == DEC_OK);
  near_("bth T", h.get("temp_c"), 24.02); near_("bth H", h.get("humidity"), 50); near_("bth bat", h.get("sensor_batt"), 85);

  // Renogy: request bytes as printed in the renogy-bt README, then a synthetic answer
  uint8_t q[8]; renogyRead(255, 256, 34, q);
  const uint8_t want[] = {255, 3, 1, 0, 0, 34, 209, 241}; is("ren request", !memcmp(q, want, 8));
  uint8_t f[80] = {255, 3, 68}; auto w = [&](int i, uint16_t val) { f[3 + 2 * i] = val >> 8; f[4 + 2 * i] = val; };
  w(0, 87); w(1, 129); w(2, 258); w(3, 33 << 8 | 0x85); w(7, 171); w(8, 204); w(9, 35); w(19, 432); w(32, 2);
  uint16_t c = crc16(f, 71); f[71] = c; f[72] = c >> 8;
  is("ren frame", renogyFrameOk(f, 73, 34)); f[10] ^= 1; is("ren bad crc", !renogyFrameOk(f, 73, 34)); f[10] ^= 1;
  Vals r; renogyParse(REN_CTRL, 256, f + 3, r);
  near_("ren V", r.get("battery_v"), 12.9); near_("ren A", r.get("battery_a"), 2.58); near_("ren W", r.get("solar_w"), 35);
  near_("ren T", r.get("temp_c"), -5); near_("ren unit T", r.get("unit_temp_c"), 33); near_("ren Wh", r.get("yield_wh"), 432);
  is("ren state", !strcmp(r.state, "MPPT"));
  printf("%d ok, %d failed\n", good, bad);
  return bad != 0;
}
