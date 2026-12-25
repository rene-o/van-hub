#pragma once
// Sends queued rows to a Google Apps Script web app (HTTPS, certificate checked against certs.h).
// A segment is deleted only after Google confirmed it; repeats are dropped by row_id in Code.gs.
#include <WiFi.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include "certs.h"
volatile bool uploadNow = false;

int httpsPost(const String &url, const String &body, String &resp) {
  NetworkClientSecure cl;
  cl.setCACert(ROOT_CAS);
  NetworkClient plain;  // http:// only for bench tests against a local receiver
  bool isHttps = url.startsWith("https://");
  HTTPClient h;
  h.setTimeout(30000);
  h.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!(isHttps ? h.begin(cl, url) : h.begin(plain, url))) return -100;
  const char *hk[] = {"Location"};
  h.collectHeaders(hk, 1);
  h.addHeader("Content-Type", "application/json");
  int code = h.POST(body);
  String loc = h.header("Location");
  if (code == 200) resp = h.getString();
  h.end();
  if ((code == 302 || code == 303) && loc.length()) {
    NetworkClientSecure c2;
    c2.setCACert(ROOT_CAS);
    HTTPClient g;
    g.setTimeout(20000);
    if (g.begin(c2, loc)) {
      int c = g.GET();
      if (c == 200) resp = g.getString();
      g.end();
    }
  }
  return code;
}

void setUploadResult(const char *fmt, ...) {
  char tmp[96];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(tmp, sizeof tmp, fmt, ap);
  va_end(ap);
  ST_LOCK();
  strlcpy(st.upResult, tmp, sizeof st.upResult);
  st.upAtMs = stamp();
  ST_UNLOCK();
  logMsg("upload: %s", tmp);
}

void uploadTask(void *) {
  uint32_t lastRun = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(2000));
    if (!uploadNow && lastRun && !passed(lastRun, cfg.uploadMin * 60000UL)) continue;
    if (cfg.gsUrl.isEmpty()) { uploadNow = false; continue; }
    if (WiFi.status() != WL_CONNECTED || !nowEpoch()) continue;  // no internet or no clock yet (HTTPS needs the date)
    uploadNow = false;
    lastRun = stamp();
    if (!qSegments()) continue;
    size_t need = ESP.getFreePsram() > 200000 ? 16000 : 40000;  // big buffers go to PSRAM where there is some
    if (ESP.getMaxAllocHeap() < need) { setUploadResult("skipped: low memory (largest block %u)", (unsigned)ESP.getMaxAllocHeap()); continue; }
    int sent = 0;
    uint32_t seg;
    String rows;
    while (sent < 30 && qTakeOldest(seg, rows)) {
      if (!rows.length()) { qDone(seg); continue; }
      String body = "{\"token\":\"" + jsonEsc(cfg.gsToken) + "\",\"dev\":\"van-hub\",\"boot\":" + String(bootId) + ",\"boot_epoch\":" +
                    String(nowEpoch() - millis() / 1000) + ",\"rows\":[" + rows + "]}";
      String resp;
      int code = httpsPost(cfg.gsUrl, body, resp);
      resp.replace(" ", "");
      if (resp.indexOf("\"ok\":true") < 0) {
        String err = resp.indexOf("\"ok\":false") >= 0 ? resp.substring(0, 80) : String("HTTP ") + code;
        setUploadResult("failed: %s", err.c_str());
        break;
      }
      qDone(seg);
      setUploadResult("ok, %d file(s)", ++sent);
    }
  }
}
