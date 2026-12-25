// Van hub: one ESP32-S3 (Super Mini, or LilyGO T-Display S3 with a screen) that reads Victron, Renogy and Xiaomi devices over Bluetooth (read only),
// shows them on a web page and, if wanted, logs them to a Google Sheet. Build: tools/build.sh   Rules: CLAUDE.md
#include "base.h"
#include "queue.h"
#include "ble.h"
#include "uploader.h"
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <esp_mac.h>
#include <esp_ota_ops.h>
#include <sys/time.h>
#include "screen.h"
#include "console.h"
#include "web.h"

#define HOSTNAME "van-hub"
#ifdef ARDUINO_LILYGO_T_DISPLAY_S3
#define FW_FILE "van_hub-tdisplay.bin"
#else
#define FW_FILE "van_hub-supermini.bin"
#endif
WebServer server(80);
char apName[24];
bool apOn = false;
static bool otaPending = false;
static uint32_t crashCount = 0;

// New firmware must first prove itself (60 s running); if it crashes or hangs before that, the board goes back
// to the previous firmware by itself.
extern "C" bool verifyRollbackLater() { return true; }

// ---------- Wi-Fi: main network, backup network, and the hub's own hotspot when neither is there ----------
static int netNow = 0;
static uint32_t tryAt = 0, upAt = 0, lostAt = 0;
bool haveNet(int i) { return (i ? cfg.ssid2 : cfg.ssid).length() > 0; }
bool setupMode() { return !haveNet(0) && !haveNet(1); }  // no network entered yet
void apStart() {
  WiFi.mode(haveNet(0) || haveNet(1) ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(apName, cfg.apPass.c_str());
  apOn = true;
  logMsg("wifi: own hotspot %s on, http://192.168.4.1", apName);
}
void netTry(int i) {
  netNow = i;
  tryAt = millis();
  WiFi.disconnect(false, false);
  WiFi.begin((i ? cfg.ssid2 : cfg.ssid).c_str(), (i ? cfg.pass2 : cfg.pass).c_str());
}
void wifiLoop() {
  if (WiFi.status() == WL_CONNECTED) {
    lostAt = 0;
    if (!upAt) {
      upAt = stamp();
      logMsg("wifi: %s, ip %s", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
      configTime(0, 0, "pool.ntp.org", "time.google.com");
      prefs.begin("sys", false);  // start with the network that worked last
      if (prefs.getInt("net", 0) != netNow) prefs.putInt("net", netNow);
      prefs.end();
    }
    if (apOn && passed(upAt, 120000) && WiFi.softAPgetStationNum() == 0) {
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      apOn = false;
      logMsg("wifi: own hotspot off");
    }
    return;
  }
  if (!lostAt) lostAt = stamp();
  if (upAt) {
    upAt = 0;
    logMsg("wifi: connection lost");
    netTry(netNow);
    return;
  }
  if (!apOn && passed(lostAt, 45000)) apStart();
  // Searching moves the hotspot to other channels, so: seldom while it is on, never while a phone is using it.
  if ((haveNet(0) || haveNet(1)) && passed(tryAt, apOn ? 60000 : 15000) && !(apOn && WiFi.softAPgetStationNum()))
    netTry(haveNet(!netNow) ? !netNow : netNow);
}

// ---------- web ----------
bool auth() {
  if (server.authenticate("admin", cfg.adminPass.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, "van-hub");
  return false;
}
bool sameOrigin() {  // another web site must not be able to press our buttons through the owner's browser
  String o = server.header("Origin");
  return !o.length() || o == "http://" + server.hostHeader();
}
bool authPost() {
  if (!auth()) return false;
  if (sameOrigin()) return true;
  server.send(403, "text/plain", "refused: request came from another site");
  return false;
}
String esc(String v) {
  v.replace("&", "&amp;");
  v.replace("'", "&#39;");
  v.replace("\"", "&quot;");
  v.replace("<", "&lt;");
  v.replace(">", "&gt;");
  return v;
}
String pageHead() {
  String t = esc(cfg.title);
  return "<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>" + t +
         "</title>" + CSS + "<nav><b>" + t + "</b><a href=/>Overview</a><a href=/devices>Devices</a><a href=/config>Settings</a>"
         "<a href=/update>Firmware</a><a href=/log>Log</a></nav>";
}
void sendPage(const String &body) { server.send(200, "text/html; charset=utf-8", pageHead() + body); }

String wifiText() {
  if (WiFi.status() == WL_CONNECTED) return "Wi-Fi " + WiFi.SSID() + " " + WiFi.RSSI() + " dBm";
  return apOn ? "own hotspot" : "Wi-Fi not connected";
}
String uploadText() {
  if (cfg.gsUrl.isEmpty()) return "not set up";
  ST_LOCK();
  Status s = st;
  ST_UNLOCK();
  return s.upAtMs ? String(s.upResult) + ", " + ageS(s.upAtMs) / 60 + " min ago" : String("nothing sent yet");
}
String headJson() {
  return "{\"fw\":\"" FW_VERSION "\",\"uptime_s\":" + String(millis() / 1000) + ",\"time\":" + nowEpoch() + ",\"wifi\":\"" + jsonEsc(wifiText()) +
         "\",\"upload\":\"" + jsonEsc(uploadText()) + "\",\"ble\":" + (bleOn ? "true" : "false") + ",\"sum\":" + summaryJson();
}
String statusJson() {
  return headJson() + ",\"ip\":\"" + WiFi.localIP().toString() + "\",\"boot\":" + bootId + ",\"reset\":" + (int)esp_reset_reason() +
         ",\"heap\":" + ESP.getFreeHeap() + ",\"heap_min\":" + ESP.getMinFreeHeap() + ",\"heap_block\":" + ESP.getMaxAllocHeap() + ",\"psram\":" +
         ESP.getFreePsram() + ",\"slot\":\"" + esp_ota_get_running_partition()->label + "\",\"new_fw_on_trial\":" + (otaPending ? "true" : "false") +
         ",\"queue\":" + qSegments() + ",\"fs_used\":" + LittleFS.usedBytes() + ",\"fs_total\":" + LittleFS.totalBytes() + ",\"dropped\":" + qDropped + screenJson() + "}";
}

void handleConfigGet() {
  if (!auth()) return;
  auto in = [](const char *label, const char *name, const String &v, const char *more = "") {
    return String(label) + "<input name=" + name + " value='" + esc(v) + "' " + more + ">";
  };
  const char *pwf = "type=password autocomplete=new-password placeholder='blank = keep'";
  sendPage("<main><form class=card method=post action=/config>" + in("Title of this page", "title", cfg.title, "maxlength=40") + in("Your name, for the greeting on the screen", "owner", cfg.owner, "maxlength=24") + "<h2>Wi-Fi (2.4 GHz)</h2>" +
           in("Network", "ssid", cfg.ssid, "maxlength=32") + in("Password", "pass", "", pwf) + in("Backup network, e.g. a phone hotspot", "ssid2", cfg.ssid2, "maxlength=32") +
           in("Backup password", "pass2", "", pwf) + "<h2>Google Sheet (optional)</h2>" + in("Apps Script web app address", "gsurl", cfg.gsUrl) +
           in("Token", "gstok", "", pwf) + in("One row per device every … minutes", "logmin", String(cfg.logMin), "type=number min=1 max=60") +
           in("Send every … minutes", "upmin", String(cfg.uploadMin), "type=number min=1 max=120") + "<h2>Other</h2>" +
           in("Read Renogy devices every … seconds", "pollsec", String(cfg.pollSec), "type=number min=20 max=3600") +
           in("New login and update password (8 or more)", "admin", "", "type=password autocomplete=new-password minlength=8 placeholder='blank = keep'") +
           "<button>Save and restart</button></form><form method=post action=/upload-now><button>Send to Google now</button></form></main>");
}
void handleConfigPost() {
  if (!authPost()) return;
  auto keep = [](const char *n, String &v) { if (server.arg(n).length()) v = server.arg(n); };
  auto num = [](const char *n, uint16_t &v, int lo, int hi) { int x = server.arg(n).toInt(); if (x >= lo && x <= hi) v = x; };
  keep("title", cfg.title);
  if (server.hasArg("owner")) { cfg.owner = server.arg("owner"); cfg.owner.trim(); }
  if (server.hasArg("ssid")) cfg.ssid = server.arg("ssid");
  if (server.hasArg("ssid2")) cfg.ssid2 = server.arg("ssid2");
  if (server.hasArg("gsurl")) { cfg.gsUrl = server.arg("gsurl"); cfg.gsUrl.trim(); }
  keep("pass", cfg.pass);
  keep("pass2", cfg.pass2);
  keep("gstok", cfg.gsToken);
  num("logmin", cfg.logMin, 1, 60);
  num("upmin", cfg.uploadMin, 1, 120);
  num("pollsec", cfg.pollSec, 20, 3600);
  if (server.arg("admin").length() >= 8) cfg.adminPass = server.arg("admin");
  cfgSave();
  sendPage("<main><p>Saved. The hub restarts now. <a href=/>Back</a></p></main>");
  delay(500);
  ESP.restart();
}

void redirect(const char *to) {
  server.sendHeader("Location", to);
  server.send(303);
}

void setupWeb() {
  static const char *hdr[] = {"Origin"};
  server.collectHeaders(hdr, 1);
  server.on("/", [] { if (auth()) sendPage(DASH); });
  server.on("/devices", [] { if (auth()) sendPage(DEVPAGE); });
  server.on("/data.json", [] { if (auth()) server.send(200, "application/json", headJson() + ",\"devices\":" + devicesJson() + "}"); });
  server.on("/devices.json", [] { if (auth()) server.send(200, "application/json", "{\"devices\":" + devicesJson() + ",\"seen\":" + seenJson() + "}"); });
  server.on("/status.json", [] { if (auth()) server.send(200, "application/json", statusJson()); });
  server.on("/log", [] { if (auth()) sendPage("<main><pre class=card>" + esc(logDump()) + "</pre></main>"); });
  server.on("/device", HTTP_POST, [] {
    if (!authPost()) return;
    String e = devPut(server.arg("i").toInt(), server.arg("mac"), server.arg("kind"), server.arg("mbid").toInt(), server.arg("key"), server.arg("name"));
    if (e.length()) sendPage("<main><p class=warn>Not saved: " + esc(e) + "</p><a href=/devices>Back</a></main>");
    else redirect("/devices");
  });
  server.on("/device-del", HTTP_POST, [] {
    if (!authPost()) return;
    bool ok = server.arg("i").length() && devDelete(server.arg("i").toInt());
    server.send(ok ? 200 : 404, "text/plain", ok ? "removed" : "no such device");
  });
  server.on("/scan", HTTP_POST, [] { if (authPost()) { scanWanted = true; redirect("/devices"); } });
  server.on("/screen.bmp", [] { if (auth()) screenShot(server); });
  server.on("/clock", HTTP_POST, [] {  // the phone tells the time (when there is no internet) and the time zone
    if (!authPost()) return;
    long e = server.arg("e").toInt(), o = server.arg("o").toInt();
    if (!nowEpoch() && e > 1700000000) { timeval t = {(time_t)e, 0}; settimeofday(&t, nullptr); logMsg("clock: set by the phone"); }
    if (server.arg("o").length() && o >= -720 && o <= 840 && o != cfg.tzMin) {
      cfg.tzMin = o;
      prefs.begin("cfg", false);
      prefs.putShort("tz", o);
      prefs.end();
      logMsg("clock: time zone %+ld min", o);
    }
    server.send(204);
  });
  server.on("/config", HTTP_GET, handleConfigGet);
  server.on("/config", HTTP_POST, handleConfigPost);
  server.on("/upload-now", HTTP_POST, [] { if (authPost()) { uploadNow = true; redirect("/"); } });
  server.on("/reboot", HTTP_POST, [] {
    if (!authPost()) return;
    server.send(200, "text/plain", "restarting");
    delay(300);
    ESP.restart();
  });
  server.on("/update", HTTP_GET, [] {
    if (auth()) sendPage("<main><form class=card method=post action=/update enctype=multipart/form-data><p>Running firmware " FW_VERSION
                         ". Choose <code>" FW_FILE "</code>, the file for this board.</p><input type=file name=fw accept=.bin required><button>Update</button>"
                         "<p class=mute>Settings and devices stay. If the new firmware fails in its first minute, the old one comes back by itself.</p></form></main>");
  });
  static bool upOk = false;
  server.on(
    "/update", HTTP_POST,
    [] {
      if (!authPost()) return;
      bool ok = upOk;
      upOk = false;
      sendPage(ok ? "<main><p>Update installed. The hub restarts now. <a href=/>Back</a></p></main>" : "<main><p class=warn>Update failed, nothing changed. See the log.</p></main>");
      delay(500);
      if (ok) ESP.restart();
    },
    [] {
      static bool allowed = false;
      HTTPUpload &up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        upOk = false;
        allowed = server.authenticate("admin", cfg.adminPass.c_str()) && sameOrigin();
        if (!allowed) return;
        logMsg("web update: started");
        screenProgress(0);
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) { allowed = false; screenProgress(-1); logMsg("web update: %s", Update.errorString()); }
      } else if (!allowed) return;
      else if (up.status == UPLOAD_FILE_WRITE) {
        if (Update.write(up.buf, up.currentSize) != up.currentSize) { allowed = false; screenProgress(-1); logMsg("web update: %s", Update.errorString()); Update.abort(); }
        else if (server.clientContentLength() > 0) screenProgress(min<uint32_t>(100, 100ULL * up.totalSize / server.clientContentLength()));
      } else if (up.status == UPLOAD_FILE_END) {
        upOk = Update.end(true);
        screenProgress(upOk ? 100 : -1);
        logMsg("web update: %s, %u bytes", upOk ? "ok" : Update.errorString(), up.totalSize);
      } else if (up.status == UPLOAD_FILE_ABORTED) { Update.abort(); screenProgress(-1); logMsg("web update: aborted"); }
    });
  server.onNotFound([] { server.send(404, "text/plain", "not found"); });
  server.begin();
}

void setup() {
  Serial.begin(115200);
  if (psramFound()) heap_caps_malloc_extmem_enable(1024);  // keep the scarce internal memory for Wi-Fi, Bluetooth and HTTPS
  logMux = xSemaphoreCreateMutex();
  stMux = xSemaphoreCreateMutex();
  cfgLoad();
  esp_reset_reason_t rr = esp_reset_reason();
  logMsg("van hub %s, boot %lu, reset reason %d", FW_VERSION, (unsigned long)bootId, (int)rr);
  esp_ota_img_states_t os;
  otaPending = esp_ota_get_state_partition(esp_ota_get_running_partition(), &os) == ESP_OK && os == ESP_OTA_IMG_PENDING_VERIFY;
  if (otaPending) logMsg("update: new firmware on trial for 60 s");
  if (!LittleFS.begin(true)) logMsg("LittleFS mount failed");
  qInit();
  // Crash guard: after 5 crash restarts in a row Bluetooth stays off, so the web page and updates still work.
  bool crashed = rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT;
  prefs.begin("sys", false);
  crashCount = crashed ? prefs.getUInt("crash", 0) + 1 : 0;
  prefs.putUInt("crash", crashCount);
  netNow = prefs.getInt("net", 0);
  prefs.end();

  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(apName, sizeof apName, "VanHub-%02X%02X", mac[4], mac[5]);
  WiFi.persistent(false);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(false);  // wifiLoop() decides
  WiFi.mode(haveNet(0) || haveNet(1) ? WIFI_STA : WIFI_AP);  // the network stack must run before the web server
  snprintf(rowPrefix, sizeof rowPrefix, "%08lx", (unsigned long)esp_random());
  if (ensurePasswords()) {
    logMsg("first start: passwords created (type \"pw\" here to see them again)");
    consolePrintPasswords();
  }
  if (!haveNet(netNow)) netNow = !netNow;
  if (haveNet(netNow)) netTry(netNow);
  else apStart();
  devLoad();
  if (cfg.gsUrl.length() && crashCount <= 3) qEvent("boot", "fw " FW_VERSION ", reset " + String((int)rr));
  setupWeb();
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(cfg.adminPass.c_str());
  ArduinoOTA.setMdnsEnabled(false);  // mDNS already runs; announce the port ourselves
  MDNS.enableArduino(3232, true);
  ArduinoOTA.onStart([] { logMsg("ota: update started"); screenProgress(0); });
  ArduinoOTA.onProgress([](unsigned a, unsigned n) { if (n) screenProgress(100ULL * a / n); });
  ArduinoOTA.onEnd([] { logMsg("ota: update done, restarting"); });
  ArduinoOTA.onError([](ota_error_t e) { logMsg("ota: error %d", (int)e); screenProgress(-1); });
  ArduinoOTA.begin();
  selfTest();
  screenBegin();
  if (crashCount <= 5) xTaskCreatePinnedToCore(bleTask, "ble", 10240, nullptr, 2, nullptr, 1);
  else logMsg("safe mode: %lu crashes in a row, Bluetooth off until a normal restart", (unsigned long)crashCount);
  xTaskCreatePinnedToCore(uploadTask, "upload", 10240, nullptr, 1, nullptr, 1);
}

void loop() {
  wifiLoop();
  server.handleClient();
  ArduinoOTA.handle();
  consoleLoop();
  histLoop();
  if (otaPending && millis() > 60000) {
    otaPending = false;
    esp_ota_mark_app_valid_cancel_rollback();
    logMsg("update: new firmware accepted");
  }
  if (crashCount && millis() > 600000) {
    prefs.begin("sys", false);
    prefs.putUInt("crash", 0);
    prefs.end();
    crashCount = 0;
  }
  delay(2);
}
