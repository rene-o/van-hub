#pragma once
#include <nvs_flash.h>
// USB serial console (115200 baud): everything the web page can do, from a computer. Type "help".
String statusJson();
void consolePrintPasswords() {
  extern char apName[];
  Serial.printf("\n  setup hotspot: %s   password: %s\n  web login: admin / %s\n\n", apName, cfg.apPass.c_str(), cfg.adminPass.c_str());
}
static bool conDirty = false;

void consoleCmd(String l) {
  l.trim();
  int sp = l.indexOf(' ');
  String c = sp < 0 ? l : l.substring(0, sp), a = sp < 0 ? "" : l.substring(sp + 1);
  a.trim();
  c.toLowerCase();
  if (!c.length()) return;
  if (c == "help" || c == "?") {
    Serial.println("status | devices | seen | scan | selftest | log | pw | reboot | factory yes\n"
                   "add <type> <address> <key or -> <modbus id or -> <name>   types: victron thermometer renogy-controller renogy-dcdc renogy-battery renogy-inverter renogy-shunt\n"
                   "del <number>\n"
                   "title <name> | owner <name> | ssid <name> | pass <pw> | ssid2 <name> | pass2 <pw> | url <apps script url> | token <t> | logmin <1-60> | upmin <1-120> | pollsec <20-3600>, then: save");
    Serial.println(SCREEN_HELP);
    return;
  }
  if (c == "status" || c == "show") { Serial.println(statusJson()); return; }
  if (c == "devices") { Serial.println(devicesJson()); return; }
  if (c == "seen") { Serial.println(seenJson()); return; }
  if (c == "scan") { scanWanted = true; Serial.println("searching for 2 minutes; type seen"); return; }
  if (c == "selftest") { Serial.println(selfTest() ? "selftest ok" : "selftest FAILED"); return; }
  if (c == "pw") { consolePrintPasswords(); return; }
  if (c == "log") { Serial.print(logDump()); return; }
  if (c == "reboot") ESP.restart();
  if (c == "del") { Serial.println(a.length() && devDelete(a.toInt()) ? "removed" : "no such device"); return; }
  if (c == "add") {
    String p[4];
    for (auto &x : p) { int s = a.indexOf(' '); x = s < 0 ? a : a.substring(0, s); a = s < 0 ? "" : a.substring(s + 1); a.trim(); }
    String e = devPut(-1, p[1], p[0], p[3] == "-" || !p[3].length() ? 255 : p[3].toInt(), p[2] == "-" ? "" : p[2], a);
    Serial.println(e.length() ? "not added: " + e : "added");
    return;
  }
  if (c == "factory" && a == "yes") {  // settings, passwords, devices and queued rows
    nvs_flash_deinit();
    nvs_flash_erase();  // really erases keys and passwords, not only marks them as deleted
    LittleFS.format();
    Serial.println("factory reset done, restarting");
    delay(300);
    ESP.restart();
  }
  int n = a.toInt();
  bool ok = true;
  if (screenCommand(c, a)) { Serial.println("ok"); return; }
  if (c == "title") cfg.title = a;
  else if (c == "owner") cfg.owner = a;
  else if (c == "ssid") cfg.ssid = a;
  else if (c == "pass") cfg.pass = a;
  else if (c == "ssid2") cfg.ssid2 = a;
  else if (c == "pass2") cfg.pass2 = a;
  else if (c == "url") cfg.gsUrl = a;
  else if (c == "token") cfg.gsToken = a;
  else if (c == "logmin" && n >= 1 && n <= 60) cfg.logMin = n;
  else if (c == "upmin" && n >= 1 && n <= 120) cfg.uploadMin = n;
  else if (c == "pollsec" && n >= 20 && n <= 3600) cfg.pollSec = n;
  else if (c == "save" && conDirty) {
    cfgSave();
    Serial.println("saved, restarting");
    delay(300);
    ESP.restart();
  } else ok = false;
  if (ok) conDirty = true;
  Serial.println(ok ? "ok (type save to keep and restart)" : "unknown command or value; type help");
}

void consoleLoop() {
  static String line;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r' || ch == '\n') { consoleCmd(line); line = ""; }
    else if (line.length() < 300) line += ch;
  }
}
