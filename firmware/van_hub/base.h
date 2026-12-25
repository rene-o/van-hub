#pragma once
// Shared basics: version, log ring, config, status lock, time helpers.
#include <Arduino.h>
#include <Preferences.h>
#include <time.h>
#include <esp_random.h>

#define FW_VERSION "0.2.1"

// ---------- timers ----------
// stamp(): now, never 0 (0 means "never"). passed(): signed, so a stamp made a moment later by another task is not "49 days ago".
uint32_t stamp() { uint32_t t = millis(); return t ? t : 1; }
bool passed(uint32_t since, uint32_t ms) { return (int32_t)(millis() - since) > (int32_t)ms; }
uint32_t ageS(uint32_t since) { int32_t d = millis() - since; return d > 0 ? d / 1000 : 0; }

// ---------- log ring (served at /log) ----------
static SemaphoreHandle_t logMux;
static char logBuf[8192];
static size_t logHead = 0;
static bool logWrapped = false;

void logMsg(const char *fmt, ...) {
  char line[240];
  uint32_t ms = millis();
  int n = snprintf(line, sizeof line, "%lu.%03lu ", (unsigned long)(ms / 1000), (unsigned long)(ms % 1000));
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(line + n, sizeof(line) - n - 2, fmt, ap);
  va_end(ap);
  size_t len = strlen(line);
  line[len++] = '\n';
  line[len] = 0;
  Serial.print(line);
  if (logMux) xSemaphoreTake(logMux, portMAX_DELAY);
  for (size_t i = 0; i < len; i++) {
    logBuf[logHead++] = line[i];
    if (logHead >= sizeof logBuf) { logHead = 0; logWrapped = true; }
  }
  if (logMux) xSemaphoreGive(logMux);
}

String logDump() {
  String out;
  out.reserve(sizeof logBuf + 1);
  xSemaphoreTake(logMux, portMAX_DELAY);
  if (logWrapped) for (size_t i = logHead; i < sizeof logBuf; i++) out += logBuf[i];
  for (size_t i = 0; i < logHead; i++) out += logBuf[i];
  xSemaphoreGive(logMux);
  return out;
}

// ---------- config (NVS) ----------
struct Cfg {
  String title, owner, ssid, pass, ssid2, pass2, gsUrl, gsToken, adminPass, apPass;
  uint16_t uploadMin, logMin, pollSec;
  int16_t tzMin;  // minutes ahead of UTC, taken from the phone that opens the web page
} cfg;
static Preferences prefs;
uint32_t bootId = 0;
char rowPrefix[10];  // random per boot, so row IDs stay unique even after a factory reset

void cfgLoad() {
  prefs.begin("cfg", false);  // read-write: creates the namespace on a new board
  cfg.title = prefs.getString("title", "Van hub");
  cfg.owner = prefs.getString("owner", "");
  cfg.tzMin = prefs.getShort("tz", 0);
  cfg.ssid = prefs.getString("ssid", "");
  cfg.pass = prefs.getString("pass", "");
  cfg.ssid2 = prefs.getString("ssid2", "");
  cfg.pass2 = prefs.getString("pass2", "");
  cfg.gsUrl = prefs.getString("gsurl", "");
  cfg.gsToken = prefs.getString("gstok", "");
  cfg.adminPass = prefs.getString("admin", "");
  cfg.apPass = prefs.getString("appass", "");
  cfg.uploadMin = prefs.getUShort("upmin", 10);
  cfg.logMin = prefs.getUShort("logmin", 5);
  cfg.pollSec = prefs.getUShort("pollsec", 60);
  prefs.end();
  prefs.begin("sys", false);
  bootId = prefs.getUInt("boot", 0) + 1;
  prefs.putUInt("boot", bootId);
  prefs.end();
}

void cfgSave() {
  prefs.begin("cfg", false);
  prefs.putString("title", cfg.title);
  prefs.putString("owner", cfg.owner);
  prefs.putShort("tz", cfg.tzMin);
  prefs.putString("ssid", cfg.ssid);
  prefs.putString("pass", cfg.pass);
  prefs.putString("ssid2", cfg.ssid2);
  prefs.putString("pass2", cfg.pass2);
  prefs.putString("gsurl", cfg.gsUrl);
  prefs.putString("gstok", cfg.gsToken);
  prefs.putString("admin", cfg.adminPass);
  prefs.putString("appass", cfg.apPass);
  prefs.putUShort("upmin", cfg.uploadMin);
  prefs.putUShort("logmin", cfg.logMin);
  prefs.putUShort("pollsec", cfg.pollSec);
  prefs.end();
}

// Passwords are made on the board at first start (no secrets in the source, so it can be built anywhere).
// They are printed on the USB serial console then, and again with the "pw" command.
String randomPass() {
  static const char al[] = "abcdefghjkmnpqrstuvwxyz23456789";  // no 0/O, 1/l/i
  String p;
  for (int i = 0; i < 12; i++) p += al[esp_random() % (sizeof(al) - 1)];
  return p;
}
bool ensurePasswords() {  // call after Wi-Fi is on (true random numbers need the radio)
  bool made = false;
  if (cfg.apPass.length() < 8) { cfg.apPass = randomPass(); made = true; }
  if (cfg.adminPass.length() < 8) { cfg.adminPass = randomPass(); made = true; }
  if (made) cfgSave();
  return made;
}

// ---------- time ----------
uint32_t nowEpoch() {
  time_t t = time(nullptr);
  return t > 1700000000 ? (uint32_t)t : 0;
}

// Common row prefix: sheet, boot id, uptime ms, epoch (0 until the clock is set), unique row id.
String rowStart(const char *sheet) {
  static volatile uint32_t seq = 0;
  uint32_t id = __atomic_add_fetch(&seq, 1, __ATOMIC_RELAXED);
  return String("{\"s\":\"") + sheet + "\",\"b\":" + bootId + ",\"up\":" + millis() + ",\"t\":" + nowEpoch() +
         ",\"row_id\":\"" + rowPrefix + "-" + id + "\"";
}

String jsonEsc(const String &s) {
  String o;
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}

// ---------- upload status (read by the web page) ----------
static SemaphoreHandle_t stMux;
struct Status {
  char upResult[96] = "never";
  uint32_t upAtMs = 0;
} st;
#define ST_LOCK() xSemaphoreTake(stMux, portMAX_DELAY)
#define ST_UNLOCK() xSemaphoreGive(stMux)
