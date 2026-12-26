#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <NetBIOS.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <Update.h>
#include <time.h>
#include "net.h"
#include "parse.h"
#include "board.h"
#include "config.h"
#include "webpage.h"

Settings S;
Data D;
UiStatus ST;
volatile bool gRedraw = true, gCalibrate = false, gRotationChanged = false, gInstall = false;
volatile int gOtaPct = -1;

static SemaphoreHandle_t mux;
void lockData() { xSemaphoreTakeRecursive(mux, portMAX_DELAY); }
void unlockData() { xSemaphoreGiveRecursive(mux); }

static Preferences prefs;
static WebServer web(80);
static DNSServer dns;
static bool apOn = false;
static String ssid, pass;
static volatile bool wantBins = true, wantCal = true;
static uint32_t staStartMs = 0;

// =============== settings ===============
static void cpy(char *d, size_t n, const char *s) { strncpy(d, s ? s : "", n - 1); d[n - 1] = 0; }

void settingsToJson(JsonObject o) {
  o["binSrc"] = S.binSrc; o["addr"] = S.addr; o["geoId"] = S.geoId; o["matched"] = S.matched;
  o["hasGreen"] = S.hasGreen; o["manualWd"] = S.manualWd; o["manualRecycle"] = S.manualRecycle; o["manualGreen"] = S.manualGreen;
  o["binNight"] = S.binNightMin; o["bringIn"] = S.bringIn; o["bringInMin"] = S.bringInMin;
  o["showRegion"] = S.showRegion; o["ekka"] = S.ekka; o["partDays"] = S.partDays;
  o["rotation"] = S.rotation; o["bright"] = S.bright; o["nightBright"] = S.nightBright;
  o["nightFrom"] = S.nightFrom; o["nightTo"] = S.nightTo; o["homeAfter"] = S.homeAfter;
  o["invert"] = S.invert; o["mirX"] = S.touchMirrorX; o["mirY"] = S.touchMirrorY; o["clock24"] = S.clock24; o["style"] = S.style; o["tune"] = S.tune; o["volume"] = S.volume; o["binChime"] = S.binChime; o["updCheck"] = S.updCheck; o["ignoreVer"] = S.ignoreVer;
  o["host"] = S.host; o["tz"] = S.tz;
}

bool settingsFromJson(JsonObjectConst o) {
  Settings old = S;
  if (o["binSrc"].is<int>()) S.binSrc = o["binSrc"];
  if (o["addr"].is<const char *>()) {
    const char *a = o["addr"];
    if (strcmp(a, S.addr)) { cpy(S.addr, sizeof S.addr, a); S.geoId[0] = 0; S.matched[0] = 0; }
  }
  if (o["geoId"].is<const char *>()) cpy(S.geoId, sizeof S.geoId, o["geoId"]);
  if (o["matched"].is<const char *>()) cpy(S.matched, sizeof S.matched, o["matched"]);
  if (o["hasGreen"].is<bool>()) S.hasGreen = o["hasGreen"];
  if (o["manualWd"].is<int>()) S.manualWd = o["manualWd"];
  if (o["manualRecycle"].is<long>()) S.manualRecycle = o["manualRecycle"];
  if (o["manualGreen"].is<long>()) S.manualGreen = o["manualGreen"];
  if (o["binNight"].is<int>()) S.binNightMin = o["binNight"];
  if (o["bringIn"].is<bool>()) S.bringIn = o["bringIn"];
  if (o["bringInMin"].is<int>()) S.bringInMin = o["bringInMin"];
  if (o["showRegion"].is<const char *>()) cpy(S.showRegion, sizeof S.showRegion, o["showRegion"]);
  if (o["ekka"].is<bool>()) S.ekka = o["ekka"];
  if (o["partDays"].is<bool>()) S.partDays = o["partDays"];
  if (o["rotation"].is<int>()) S.rotation = (uint8_t)o["rotation"].as<int>() & 3;
  if (o["bright"].is<int>()) S.bright = o["bright"];
  if (o["nightBright"].is<int>()) S.nightBright = o["nightBright"];
  if (o["nightFrom"].is<int>()) S.nightFrom = o["nightFrom"];
  if (o["nightTo"].is<int>()) S.nightTo = o["nightTo"];
  if (o["homeAfter"].is<int>()) S.homeAfter = o["homeAfter"];
  if (o["invert"].is<bool>()) S.invert = o["invert"];
  if (o["mirX"].is<bool>()) S.touchMirrorX = o["mirX"];
  if (o["mirY"].is<bool>()) S.touchMirrorY = o["mirY"];
  if (o["clock24"].is<bool>()) S.clock24 = o["clock24"];
  if (o["style"].is<int>()) S.style = (uint8_t)constrain(o["style"].as<int>(), 0, 2);
  if (o["tune"].is<int>()) S.tune = (uint8_t)constrain(o["tune"].as<int>(), 0, 4);
  if (o["volume"].is<int>()) S.volume = (uint8_t)constrain(o["volume"].as<int>(), 0, 100);
  if (o["binChime"].is<bool>()) S.binChime = o["binChime"];
  if (o["updCheck"].is<bool>()) S.updCheck = o["updCheck"];
  if (o["ignoreVer"].is<const char *>()) cpy(S.ignoreVer, sizeof S.ignoreVer, o["ignoreVer"]);
  if (o["host"].is<const char *>() && strlen(o["host"].as<const char *>())) cpy(S.host, sizeof S.host, o["host"]);
  if (o["tz"].is<const char *>() && strlen(o["tz"].as<const char *>())) cpy(S.tz, sizeof S.tz, o["tz"]);
  if (S.rotation != old.rotation) gRotationChanged = true;
  if (S.invert != old.invert) boardInvert(S.invert);
  touchSetMirror(S.touchMirrorX, S.touchMirrorY);
  if (strcmp(S.tz, old.tz)) { setenv("TZ", S.tz, 1); tzset(); }
  bool calChanged = strcmp(S.showRegion, old.showRegion) != 0;
  if (calChanged) requestSync(false, true);
  gRedraw = true;
  return S.binSrc != old.binSrc || strcmp(S.addr, old.addr) || S.hasGreen != old.hasGreen || S.manualWd != old.manualWd ||
         S.manualRecycle != old.manualRecycle || S.manualGreen != old.manualGreen;
}

void saveSettings() {
  JsonDocument doc;
  settingsToJson(doc.to<JsonObject>());
  String s; serializeJson(doc, s);
  prefs.putString("cfg", s);
}

void saveCal(const float c[6]) { prefs.putBytes("cal", c, sizeof(float) * 6); }
bool loadCal(float c[6]) { return prefs.getBytes("cal", c, sizeof(float) * 6) == sizeof(float) * 6; }

// =============== cached data ===============
void saveData() {
  JsonDocument doc;
  lockData();
  JsonArray b = doc["bins"].to<JsonArray>();
  for (int i = 0; i < BIN_COUNT; i++) { JsonArray x = b.add<JsonArray>(); x.add(D.bin[i].next); x.add(D.bin[i].period); }
  JsonArray h = doc["hol"].to<JsonArray>();
  for (int i = 0; i < D.nHol; i++) { JsonArray x = h.add<JsonArray>(); x.add(D.hol[i].day); x.add(D.hol[i].flags); x.add(D.hol[i].name); }
  JsonArray t = doc["terms"].to<JsonArray>();
  for (int i = 0; i < D.nTerm; i++) { JsonArray x = t.add<JsonArray>(); x.add(D.term[i].year); x.add(D.term[i].n); x.add(D.term[i].start); x.add(D.term[i].end); }
  doc["binSync"] = D.binSync; doc["holSync"] = D.holSync; doc["termSync"] = D.termSync;
  doc["outDay"] = D.outDay; doc["doneDay"] = D.doneDay;
  unlockData();
  File f = LittleFS.open("/data.json", "w");
  if (f) { serializeJson(doc, f); f.close(); }
}

static bool loadData() {
  File f = LittleFS.open("/data.json", "r");
  if (!f) return false;
  JsonDocument doc;
  DeserializationError e = deserializeJson(doc, f);
  f.close();
  if (e) return false;
  JsonArray b = doc["bins"];
  for (int i = 0; i < BIN_COUNT && i < (int)b.size(); i++) { D.bin[i].next = b[i][0]; D.bin[i].period = b[i][1] | (i ? 14 : 7); }
  JsonArray h = doc["hol"];
  if (h.size()) { D.nHol = 0; for (JsonArray x : h) D.addHoliday(x[0], x[2] | "", x[1]); D.sortHolidays(); }
  JsonArray t = doc["terms"];
  if (t.size()) { D.nTerm = 0; for (JsonArray x : t) D.addTerm(x[0], x[1], x[2], x[3]); D.sortTerms(); }
  D.binSync = doc["binSync"] | 0; D.holSync = doc["holSync"] | 0; D.termSync = doc["termSync"] | 0;
  D.outDay = doc["outDay"] | 0; D.doneDay = doc["doneDay"] | 0;
  return true;
}

void storeBegin() {
  mux = xSemaphoreCreateRecursiveMutex();
  prefs.begin("daypulse", false);
  String cfg = prefs.getString("cfg", "");
  if (cfg.length()) {
    JsonDocument doc;
    if (!deserializeJson(doc, cfg)) settingsFromJson(doc.as<JsonObjectConst>());
  }
  gRotationChanged = false;
  ssid = prefs.getString("ssid", ""); pass = prefs.getString("pass", "");
  if (!LittleFS.begin(true)) Serial.println("[fs] LittleFS mount failed");
  D.loadBuiltIn();
  addBuiltInShow(D, S.showRegion);
  if (loadData()) Serial.println("[fs] cached data loaded");
  setenv("TZ", S.tz, 1); tzset();
}

// =============== time ===============
bool nowLocal(Now &n) {
  time_t t = time(nullptr);
  if (t < 1700000000) return false;
  struct tm tm; localtime_r(&t, &tm);
  n.day = dayNum(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
  n.min = tm.tm_hour * 60 + tm.tm_min;
  n.sec = tm.tm_sec;
  return true;
}

// =============== fetching ===============
static const char *UA = "Mozilla/5.0 (DayPulse; ESP32) AppleWebKit/537.36 (KHTML, like Gecko)";
// Government sites get a normal desktop-browser request: some serve bots a different page.
static const char *BROWSER_UA = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";

static int httpOpen(HTTPClient &http, WiFiClientSecure &cl, const String &url, bool browser = false) {
  cl.setInsecure();
  cl.setTimeout(20);
  http.setUserAgent(browser ? BROWSER_UA : UA);
  http.setTimeout(20000);
  http.useHTTP10(!browser);  // browser mode speaks HTTP/1.1 (chunked replies are decoded below)
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  const char *hdrs[] = {"Transfer-Encoding", "Content-Type", "Content-Encoding"};
  http.collectHeaders(hdrs, 3);
  if (!http.begin(cl, url)) return -1;
  if (browser) {
    http.addHeader("Accept", "text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8");
    http.addHeader("Accept-Language", "en-AU,en;q=0.9");
    http.addHeader("Accept-Encoding", "identity");
    http.addHeader("Cache-Control", "no-cache");
  } else http.addHeader("Accept", "text/html,application/json");
  return http.GET();
}

// Reads a response body, undoing chunked transfer encoding.
struct Body {
  WiFiClient *s; bool chunked; long left = 0; bool end = false; uint32_t last; long size, done = 0;
  Body(HTTPClient &h) : s(h.getStreamPtr()), chunked(h.header("Transfer-Encoding").equalsIgnoreCase("chunked")), last(millis()), size(h.getSize()) {}
  bool waitByte() {
    while (!s->available()) { if (!s->connected() || millis() - last > 15000) return false; delay(2); }
    last = millis(); return true;
  }
  int readLine(char *b, int n) { int k = 0; while (waitByte()) { int c = s->read(); if (c == '\n') break; if (c != '\r' && k < n - 1) b[k++] = c; } b[k] = 0; return k; }
  int read(char *buf, int n) {
    if (end || (!chunked && size > 0 && done >= size)) return 0;
    if (chunked && left == 0) {
      char ln[24]; readLine(ln, sizeof ln);
      if (!ln[0]) readLine(ln, sizeof ln);  // CRLF after the previous chunk
      left = strtol(ln, nullptr, 16);
      if (left <= 0) { end = true; return 0; }
    }
    if (!waitByte()) { end = true; return 0; }
    int a = s->available();
    if (a > n) a = n;
    if (chunked && a > left) a = (int)left;
    if (!chunked && size > 0 && a > size - done) a = (int)(size - done);
    int got = s->readBytes(buf, a);
    if (chunked) left -= got;
    done += got;
    return got;
  }
};

// What the last fetch of each page looked like (shown on the settings page)
struct Diag { int code = 0; long bytes = 0; int tables = 0, rows = 0, lines = 0; char title[80] = ""; char sample[96] = ""; char ctype[40] = ""; };
enum { DG_HOL, DG_SHOW, DG_TERM, DG_FUTURE, DG_N };
static Diag diag[DG_N];
static const char *PAGE_URL[DG_N] = {
  "https://www.qld.gov.au/recreation/travel/holidays/public",
  "https://www.qld.gov.au/recreation/travel/holidays/show",
  "https://education.qld.gov.au/about-us/calendar/term-dates",
  "https://education.qld.gov.au/about-us/calendar/future-dates",
};

static bool fetchHtml(int which, HtmlScanner &sc, char *err, size_t en) {
  const char *url = PAGE_URL[which];
  Diag &dg = diag[which]; dg = Diag();
  WiFiClientSecure cl; HTTPClient http;
  int code = httpOpen(http, cl, url, true);
  dg.code = code;
  snprintf(dg.ctype, sizeof dg.ctype, "%s", http.header("Content-Type").c_str());
  if (code != 200) { snprintf(err, en, "HTTP %d", code); http.end(); return false; }
  Body body(http);
  static char buf[1024];
  long total = 0;
  while (!sc.done && total < 900000) {
    int n = body.read(buf, sizeof buf);
    if (n <= 0) break;
    sc.feed(buf, n); total += n;
  }
  sc.finish();
  http.end();
  dg.bytes = total; dg.tables = sc.tables; dg.rows = sc.rowsSeen; dg.lines = sc.linesSeen;
  snprintf(dg.title, sizeof dg.title, "%s", sc.title); snprintf(dg.sample, sizeof dg.sample, "%s", sc.sample);
  Serial.printf("[sync] HTTP %d %s %ld bytes, %d tables %d rows %d lines, title '%s': %s\n", code, body.chunked ? "chunked" : "", total,
                sc.tables, sc.rowsSeen, sc.linesSeen, sc.title, url);
  return total > 0;
}

// /debug?p=0..3 : download exactly what DayPulse receives from a page
static void handleDebugRaw();

static bool fetchJson(const String &url, JsonDocument &doc, char *err, size_t en) {
  WiFiClientSecure cl; HTTPClient http;
  int code = httpOpen(http, cl, url);
  if (code != 200) { snprintf(err, en, "Council HTTP %d", code); http.end(); return false; }
  DeserializationError e = deserializeJson(doc, http.getStream());
  http.end();
  if (e) { snprintf(err, en, "Council reply unreadable"); return false; }
  return true;
}

static String urlEncode(const char *s) {
  String o; char h[4];
  for (; *s; s++) {
    if (isalnum((unsigned char)*s) || strchr("-_.~", *s)) o += *s;
    else { snprintf(h, sizeof h, "%%%02X", (uint8_t)*s); o += h; }
  }
  return o;
}

static const char *GC = "https://www.goldcoast.qld.gov.au";

static bool syncBins() {
  char err[48] = "";
  Now now; bool haveNow = nowLocal(now);
  if (S.binSrc == SRC_MANUAL) {
    lockData();
    if (haveNow) manualToBins(D, S, now.day);
    D.binErr[0] = 0; D.binSync = time(nullptr);
    unlockData();
    return true;
  }
  if (!S.addr[0]) { lockData(); cpy(D.binErr, sizeof D.binErr, "No address set"); unlockData(); return true; }
  bool ok = false;
  for (int attempt = 0; attempt < 2 && !ok; attempt++) {
    if (!S.geoId[0]) {
      JsonDocument doc;
      String url = String(GC) + "/api/v1/myarea/searchfuzzy?keywords=" + urlEncode(S.addr) + "&maxresults=1";
      if (!fetchJson(url, doc, err, sizeof err)) break;
      JsonArray items = doc["Items"].as<JsonArray>();
      if (items.isNull() || !items.size()) { cpy(err, sizeof err, "Address not found"); break; }
      cpy(S.geoId, sizeof S.geoId, items[0]["Id"] | "");
      cpy(S.matched, sizeof S.matched, items[0]["AddressSingleLine"] | S.addr);
      if (!S.geoId[0]) { cpy(err, sizeof err, "Address not found"); break; }
      saveSettings();
      Serial.printf("[bins] %s -> %s\n", S.matched, S.geoId);
    }
    JsonDocument doc;
    String url = String(GC) + "/ocapi/Public/myarea/wasteservices?geolocationid=" + S.geoId + "&ocsvclang=en-AU";
    if (!fetchJson(url, doc, err, sizeof err)) break;
    const char *html = doc["responseContent"] | "";
    if (!html[0]) { S.geoId[0] = 0; cpy(err, sizeof err, "No bin service at that address"); continue; }
    int32_t got[BIN_COUNT] = {0, 0, 0};
    int n = parseWasteHtml(html, got);
    if (!n) { cpy(err, sizeof err, "Couldn't read the schedule"); break; }
    lockData();
    for (int i = 0; i < BIN_COUNT; i++) if (got[i]) D.bin[i].next = got[i];
    D.bin[BIN_GENERAL].period = 7; D.bin[BIN_RECYCLE].period = 14; D.bin[BIN_GREEN].period = 14;
    unlockData();
    ok = true;
  }
  lockData();
  if (ok) { D.binSync = time(nullptr); D.binErr[0] = 0; } else cpy(D.binErr, sizeof D.binErr, err);
  unlockData();
  Serial.printf("[bins] %s\n", ok ? "updated" : err);
  return ok;
}

static Data scratch;  // big: keep off the task stack

static bool syncHolidays() {
  char err[48] = "";
  scratch.nHol = 0;
  HolidayReader hr(&scratch);
  bool ok = fetchHtml(DG_HOL, hr, err, sizeof err) && hr.rows > 3;
  if (!ok && !err[0]) snprintf(err, sizeof err, "Read %ld KB, %s", hr.received() / 1024, hr.sawTable ? "table unreadable" : "no table found");
  if (ok && S.showRegion[0]) {
    ShowReader sr(&scratch, S.showRegion);
    char e2[48];
    fetchHtml(DG_SHOW, sr, e2, sizeof e2);
    if (!sr.found) addBuiltInShow(scratch, S.showRegion);
    Serial.printf("[hol] show holidays for '%s': %d\n", S.showRegion, sr.found);
  }
  lockData();
  if (ok) {
    scratch.sortHolidays();
    memcpy(D.hol, scratch.hol, sizeof(Holiday) * scratch.nHol); D.nHol = scratch.nHol;
    D.holSync = time(nullptr); D.holErr[0] = 0;
  } else cpy(D.holErr, sizeof D.holErr, err[0] ? err : "Couldn't read holiday table");
  unlockData();
  Serial.printf("[hol] %s (%d)\n", ok ? "updated" : D.holErr, scratch.nHol);
  return ok;
}

static bool syncTerms() {
  char err[48] = "";
  Now now; int year = 2026;
  if (nowLocal(now)) { int m, d; ymd(now.day, year, m, d); }
  lockData(); scratch.nTerm = D.nTerm; memcpy(scratch.term, D.term, sizeof(Term) * D.nTerm); unlockData();
  TermReader a(&scratch, year);
  fetchHtml(DG_TERM, a, err, sizeof err);
  TermReader b(&scratch, year + 1);
  fetchHtml(DG_FUTURE, b, err, sizeof err);
  bool ok = a.found + b.found >= 4;
  if (!ok) snprintf(err, sizeof err, "Read %ld+%ld KB, %d terms found", a.received() / 1024, b.received() / 1024, a.found + b.found);
  lockData();
  if (ok) {
    scratch.sortTerms();
    memcpy(D.term, scratch.term, sizeof(Term) * scratch.nTerm); D.nTerm = scratch.nTerm;
    D.termSync = time(nullptr); D.termErr[0] = 0;
  } else cpy(D.termErr, sizeof D.termErr, err[0] ? err : "Couldn't read term dates");
  unlockData();
  Serial.printf("[terms] found %d + %d\n", a.found, b.found);
  return ok;
}

void requestSync(bool bins, bool cal) { if (bins) wantBins = true; if (cal) wantCal = true; }

// =============== firmware updates from GitHub ===============
static String updUrl;
static volatile bool wantUpd = false;
static uint32_t lastUpdCheck = 0;
void requestUpdateCheck() { wantUpd = true; }

// "b1.2.0" / "v1.3.0": compare the numbers; an official v beats a beta b of the same numbers
static long verKey(const char *v) {
  int a = 0, b = 0, c = 0; const char *p = v; while (*p && !isdigit((unsigned char)*p)) p++;
  sscanf(p, "%d.%d.%d", &a, &b, &c);
  return ((long)a * 1000 + b) * 1000 * 10 + (long)c * 10 + (tolower((unsigned char)v[0]) == 'v' ? 1 : 0);
}

static void checkGithub() {
  ST.updChecking = true; gRedraw = true;
  WiFiClientSecure cl; HTTPClient http;
  cl.setInsecure();
  http.setUserAgent("DayPulse/" DP_VERSION);
  http.setTimeout(15000);
  http.useHTTP10(true);
  String api = "https://api.github.com/repos/" GH_REPO "/releases/latest";
  ST.updErr[0] = 0;
  if (http.begin(cl, api)) {
    http.addHeader("Accept", "application/vnd.github+json");
    int code = http.GET();
    if (code == 200) {
      JsonDocument filter;
      filter["tag_name"] = true;
      filter["assets"][0]["name"] = true;
      filter["assets"][0]["browser_download_url"] = true;
      JsonDocument doc;
      if (!deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter))) {
        const char *tag = doc["tag_name"] | "";
        String url;
        for (JsonObject a : doc["assets"].as<JsonArray>()) if (!strcmp(a["name"] | "", GH_ASSET)) url = a["browser_download_url"] | "";
        snprintf(ST.updVer, sizeof ST.updVer, "%s", tag);
        bool newer = tag[0] && verKey(tag) > verKey(DP_VERSION) && url.length();
        bool was = ST.updAvail;
        ST.updAvail = newer; updUrl = url;
        if (newer && !was && strcmp(S.ignoreVer, tag)) ST.updPrompt = true;
        Serial.printf("[update] latest %s, running %s%s\n", tag, DP_VERSION, newer ? " -> update available" : "");
        if (tag[0] && !url.length()) snprintf(ST.updErr, sizeof ST.updErr, "Release %s has no %s", tag, GH_ASSET);
      } else snprintf(ST.updErr, sizeof ST.updErr, "GitHub reply unreadable");
    } else if (code == 404) snprintf(ST.updErr, sizeof ST.updErr, "No releases yet on " GH_REPO);
    else snprintf(ST.updErr, sizeof ST.updErr, "GitHub HTTP %d", code);
    http.end();
  }
  lastUpdCheck = millis();
  ST.updChecking = false; gRedraw = true;
}

void showOtaProgress(int pct);
bool installUpdate() {
  if (!updUrl.length()) return false;
  Serial.printf("[update] installing %s\n", ST.updVer);
  gOtaPct = 0; showOtaProgress(0);
  WiFiClientSecure cl; HTTPClient http;
  cl.setInsecure();
  http.setUserAgent("DayPulse/" DP_VERSION);
  http.setTimeout(20000);
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);  // GitHub sends release files from another host
  bool ok = false;
  if (http.begin(cl, updUrl) && http.GET() == 200) {
    int size = http.getSize();
    if (Update.begin(size > 0 ? size : UPDATE_SIZE_UNKNOWN)) {
      WiFiClient *s = http.getStreamPtr();
      static uint8_t buf[2048];
      int got = 0; uint32_t last = millis();
      while ((size <= 0 || got < size) && millis() - last < 20000) {
        int a = s->available();
        if (a > 0) {
          int n = s->readBytes(buf, a > (int)sizeof buf ? sizeof buf : a);
          if (Update.write(buf, n) != (size_t)n) break;
          got += n; last = millis();
          if (size > 0) { int p = (int)((long)got * 100 / size); if (p != gOtaPct) { gOtaPct = p; showOtaProgress(p); } }
        } else if (!s->connected()) break;
        else delay(2);
      }
      ok = Update.end(true) && (size <= 0 || got == size);
      if (!ok) Update.printError(Serial);
    }
  }
  http.end();
  if (ok) { Serial.println("[update] done, restarting"); delay(500); ESP.restart(); }
  snprintf(ST.updErr, sizeof ST.updErr, "Update download failed");
  gOtaPct = -1; gRedraw = true;
  return false;
}

static void syncTask(void *) {
  uint32_t binRetry = 0, calRetry = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(2000));
    if (WiFi.status() != WL_CONNECTED) continue;
    Now now;
    if (!nowLocal(now)) continue;
    uint32_t t = time(nullptr);
    bool binDue = wantBins || (t - D.binSync > SYNC_BINS_HOURS * 3600UL && millis() > binRetry);
    bool calDue = wantCal || ((t - D.holSync > SYNC_CAL_HOURS * 3600UL || t - D.termSync > SYNC_CAL_HOURS * 3600UL) && millis() > calRetry);
    bool updDue = wantUpd || (S.updCheck && lastUpdCheck && millis() - lastUpdCheck > UPDATE_CHECK_HOURS * 3600000UL);
    if (updDue && !binDue && !calDue) { wantUpd = false; checkGithub(); continue; }
    if (!binDue && !calDue) continue;
    ST.syncing = true; gRedraw = true;
    if (binDue) { wantBins = false; if (!syncBins()) binRetry = millis() + RETRY_MIN * 60000UL; }
    if (calDue) {
      wantCal = false;
      bool a = syncHolidays(), b = syncTerms();
      if (!a || !b) calRetry = millis() + RETRY_MIN * 60000UL;
    }
    saveData();
    ST.syncing = false;
    ST.syncProblem = D.binErr[0] || D.holErr[0] || D.termErr[0];
    gRedraw = true;
  }
}

// =============== web ===============
static void sendJson(JsonDocument &doc, int code = 200) {
  String s; serializeJson(doc, s);
  web.send(code, "application/json", s);
}

static void fmtStamp(uint32_t t, char *o, size_t n) {
  if (!t) { cpy(o, n, "never"); return; }
  time_t tt = t; struct tm tm; localtime_r(&tt, &tm);
  strftime(o, n, "%a %d %b %H:%M", &tm);
}

void timerApi(const String &a, long sec);   // in DayPulse.ino
void timerState(JsonObject o);
void tunePreview();

static void stateJson(JsonDocument &doc) {
  doc["ver"] = DP_VERSION;
  timerState(doc["timer"].to<JsonObject>());
  JsonObject up = doc["update"].to<JsonObject>();
  up["latest"] = ST.updVer; up["available"] = ST.updAvail; up["checking"] = ST.updChecking; up["error"] = ST.updErr; up["repo"] = GH_REPO;
  doc["ip"] = ST.ip; doc["host"] = S.host; doc["ssid"] = ssid; doc["wifi"] = ST.wifi; doc["setup"] = apOn;
  doc["touch"] = touchResistive() ? "resistive" : "capacitive";
  settingsToJson(doc["s"].to<JsonObject>());
  char b[32];
  lockData();
  fmtStamp(D.binSync, b, sizeof b); doc["binSync"] = b; doc["binErr"] = D.binErr;
  fmtStamp(D.holSync, b, sizeof b); doc["holSync"] = b; doc["holErr"] = D.holErr;
  fmtStamp(D.termSync, b, sizeof b); doc["termSync"] = b; doc["termErr"] = D.termErr;
  doc["syncing"] = ST.syncing;
  JsonArray dga = doc["diag"].to<JsonArray>();
  static const char *DN[DG_N] = {"Public holidays page", "Show holidays page", "Term dates page", "Future dates page"};
  for (int i = 0; i < DG_N; i++) {
    JsonObject o = dga.add<JsonObject>();
    o["name"] = DN[i]; o["code"] = diag[i].code; o["kb"] = diag[i].bytes / 1024; o["tables"] = diag[i].tables; o["rows"] = diag[i].rows;
    o["lines"] = diag[i].lines; o["title"] = diag[i].title; o["sample"] = diag[i].sample; o["type"] = diag[i].ctype;
  }
  Now now;
  if (nowLocal(now)) {
    BinView v = binView(D, S, now);
    if (v.day) {
      fmtDay(v.day, b, sizeof b, true); doc["nextBin"] = b;
      const char *nm[] = {"General", "Recycling", "Green"};
      JsonArray a = doc["nextBins"].to<JsonArray>();
      for (int i = 0; i < BIN_COUNT; i++) if (v.mask & (1 << i)) a.add(nm[i]);
    }
    const Holiday *h = nullptr;
    for (int i = 0; i < D.nHol && !h; i++) if (D.hol[i].day >= now.day && holidayVisible(D.hol[i], S) && !(D.hol[i].flags & HF_PART)) h = &D.hol[i];
    if (h) { fmtDay(h->day, b, sizeof b); doc["nextHol"] = String(h->name) + " - " + b; }
    char t[24]; snprintf(t, sizeof t, "%02d:%02d", now.min / 60, now.min % 60); doc["time"] = t;
  }
  JsonArray tr = doc["terms"].to<JsonArray>();
  for (int i = 0; i < D.nTerm; i++) {
    char s1[24], s2[24]; fmtDay(D.term[i].start, s1, sizeof s1); fmtDay(D.term[i].end, s2, sizeof s2);
    char l[64]; snprintf(l, sizeof l, "%d Term %d: %s - %s", D.term[i].year, D.term[i].n, s1, s2); tr.add(l);
  }
  JsonArray hl = doc["hols"].to<JsonArray>();
  for (int i = 0; i < D.nHol; i++) {
    if (!holidayVisible(D.hol[i], S)) continue;
    int y, m, d; ymd(D.hol[i].day, y, m, d);
    char l[72]; snprintf(l, sizeof l, "%s %d %s %d: %s", wdShort(weekday(D.hol[i].day)), d, monShort(m), y, D.hol[i].name); hl.add(l);
  }
  unlockData();
}

static void handleSettings() {
  JsonDocument doc;
  if (deserializeJson(doc, web.arg("plain"))) { web.send(400, "text/plain", "Bad JSON"); return; }
  bool binChanged = settingsFromJson(doc.as<JsonObjectConst>());
  saveSettings();
  if (binChanged) { lockData(); D.outDay = 0; D.doneDay = 0; for (auto &b : D.bin) b.next = 0; unlockData(); requestSync(true, false); }
  JsonDocument out; stateJson(out); sendJson(out);
}

static void handleWifi() {
  JsonDocument doc;
  if (deserializeJson(doc, web.arg("plain"))) { web.send(400, "text/plain", "Bad JSON"); return; }
  ssid = doc["ssid"] | ""; pass = doc["pass"] | "";
  prefs.putString("ssid", ssid); prefs.putString("pass", pass);
  if (doc["s"].is<JsonObject>()) { if (settingsFromJson(doc["s"].as<JsonObjectConst>())) requestSync(true, false); saveSettings(); }
  web.send(200, "application/json", "{\"ok\":true}");
  delay(400);
  WiFi.mode(apOn ? WIFI_AP_STA : WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  staStartMs = millis();
}

static void handleScan() {
  int n = WiFi.scanNetworks(false, false);
  JsonDocument doc; JsonArray a = doc.to<JsonArray>();
  for (int i = 0; i < n && i < 30; i++) {
    bool dup = false;
    for (JsonObject o : a) if (o["s"] == WiFi.SSID(i)) dup = true;
    if (dup || !WiFi.SSID(i).length()) continue;
    JsonObject o = a.add<JsonObject>(); o["s"] = WiFi.SSID(i); o["r"] = WiFi.RSSI(i); o["l"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();
  sendJson(doc);
}

static void handleUpdateDone() {
  bool ok = !Update.hasError();
  web.send(ok ? 200 : 500, "text/plain", ok ? "OK - restarting" : Update.errorString());
  if (ok) { delay(800); ESP.restart(); }
  gOtaPct = -1; gRedraw = true;
}
void showOtaProgress(int pct);
static void handleUpdateChunk() {
  HTTPUpload &u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    Serial.printf("[ota] %s\n", u.filename.c_str());
    gOtaPct = 0;
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (Update.write(u.buf, u.currentSize) != u.currentSize) Update.printError(Serial);
    size_t total = web.header("Content-Length").toInt();
    if (total) { gOtaPct = (int)(u.totalSize * 100 / total); showOtaProgress(gOtaPct); }
  } else if (u.status == UPLOAD_FILE_END) {
    if (!Update.end(true)) Update.printError(Serial);
    gOtaPct = 100;
  }
}

static void handleDebugRaw() {
  int p = web.arg("p").toInt();
  if (p < 0 || p >= DG_N) p = 0;
  WiFiClientSecure cl; HTTPClient http;
  int code = httpOpen(http, cl, PAGE_URL[p], true);
  static const char *FN[DG_N] = {"public-holidays", "show-holidays", "term-dates", "future-dates"};
  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.sendHeader("Content-Disposition", String("attachment; filename=daypulse-") + FN[p] + ".txt");
  web.send(200, "text/plain", "");
  String head = String("DayPulse ") + DP_VERSION + " debug\nURL: " + PAGE_URL[p] + "\nHTTP: " + code + "\nContent-Type: " +
                http.header("Content-Type") + "\nTransfer-Encoding: " + http.header("Transfer-Encoding") + "\n----\n";
  web.sendContent(head);
  if (code > 0) {
    Body body(http);
    static char buf[1024];
    long total = 0; int n;
    while (total < 600000 && (n = body.read(buf, sizeof buf)) > 0) { web.sendContent(buf, n); total += n; }
  }
  http.end();
  web.sendContent("");
}

static void webBegin() {
  web.on("/", HTTP_GET, [] { web.sendHeader("Cache-Control", "no-store"); web.send_P(200, "text/html", WEBPAGE); });
  web.on("/api/state", HTTP_GET, [] { JsonDocument d; stateJson(d); sendJson(d); });
  web.on("/api/settings", HTTP_POST, handleSettings);
  web.on("/api/wifi", HTTP_POST, handleWifi);
  web.on("/api/scan", HTTP_GET, handleScan);
  web.on("/api/sync", HTTP_POST, [] { requestSync(true, true); web.send(200, "application/json", "{\"ok\":true}"); });
  web.on("/api/calibrate", HTTP_POST, [] { gCalibrate = true; web.send(200, "application/json", "{\"ok\":true}"); });
  web.on("/api/bins", HTTP_POST, [] {  // mark out / in / undo from the web page
    String a = web.arg("a"); Now now;
    if (nowLocal(now)) { lockData(); if (a == "undo") binUndo(D, S, now); else binTap(D, S, now); unlockData(); saveData(); gRedraw = true; }
    JsonDocument d; stateJson(d); sendJson(d);
  });
  web.on("/debug", HTTP_GET, handleDebugRaw);
  web.on("/api/update", HTTP_POST, [] {  // a=check | install | ignore
    String a = web.arg("a");
    if (a == "check") wantUpd = true;
    else if (a == "ignore") { cpy(S.ignoreVer, sizeof S.ignoreVer, ST.updVer); saveSettings(); ST.updPrompt = false; gRedraw = true; }
    else if (a == "install") gInstall = true;
    JsonDocument d; stateJson(d); sendJson(d);
  });
  web.on("/api/timer", HTTP_POST, [] {  // a=start&s=SECONDS | pause | resume | reset | stop (the alarm) | preview
    timerApi(web.arg("a"), web.arg("s").toInt());
    JsonDocument d; stateJson(d); sendJson(d);
  });
  web.on("/api/reboot", HTTP_POST, [] { web.send(200, "text/plain", "ok"); delay(300); ESP.restart(); });
  const char *hdrs[] = {"Content-Length"};
  web.collectHeaders(hdrs, 1);
  web.on("/update", HTTP_POST, handleUpdateDone, handleUpdateChunk);
  web.onNotFound([] {
    if (apOn) { web.sendHeader("Location", "http://192.168.4.1/"); web.send(302, "text/plain", ""); }
    else web.send(404, "text/plain", "Not found");
  });
  web.begin();
}

// =============== USB setup (Improv Wi-Fi + DayPulse commands) ===============
static void improvSend(uint8_t type, const uint8_t *data, uint8_t len) {
  uint8_t h[9] = {'I', 'M', 'P', 'R', 'O', 'V', 1, type, len};
  uint8_t sum = 0;
  for (int i = 0; i < 9; i++) sum += h[i];
  for (int i = 0; i < len; i++) sum += data[i];
  Serial.write(h, 9); if (len) Serial.write(data, len); Serial.write(sum); Serial.write('\n');
}
static void improvState() {
  uint8_t st = WiFi.status() == WL_CONNECTED ? 0x04 : (ssid.length() ? 0x03 : 0x02);
  improvSend(0x01, &st, 1);
}
static void improvResult(uint8_t cmd, const char *const *strs, int n) {
  uint8_t b[200]; int p = 2;
  for (int i = 0; i < n; i++) { int l = strlen(strs[i]); if (p + 1 + l > (int)sizeof b) break; b[p++] = l; memcpy(b + p, strs[i], l); p += l; }
  b[0] = cmd; b[1] = p - 2;
  improvSend(0x04, b, p);
}
static void improvUrl(uint8_t cmd) {
  String url = "http://" + WiFi.localIP().toString() + "/";
  const char *s[] = {url.c_str()};
  improvResult(cmd, s, 1);
}

static void improvFrame(const uint8_t *f, int n) {
  uint8_t type = f[7], len = f[8];
  if (type != 0x03 || len < 2) return;
  const uint8_t *d = f + 9;
  uint8_t cmd = d[0];
  if (cmd == 0x01) {  // Wi-Fi settings
    int p = 2; uint8_t sl = d[p++]; String s((const char *)d + p, sl); p += sl;
    uint8_t pl = d[p++]; String pw((const char *)d + p, pl);
    ssid = s; pass = pw; prefs.putString("ssid", ssid); prefs.putString("pass", pass);
    uint8_t st = 0x03; improvSend(0x01, &st, 1);
    WiFi.mode(apOn ? WIFI_AP_STA : WIFI_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);
    if (WiFi.status() == WL_CONNECTED) { st = 0x04; improvSend(0x01, &st, 1); improvUrl(0x01); }
    else { uint8_t e = 0x03; improvSend(0x02, &e, 1); }
    staStartMs = millis();
  } else if (cmd == 0x02) {
    improvState();
    if (WiFi.status() == WL_CONNECTED) improvUrl(0x02);
  } else if (cmd == 0x03) {
    const char *s[] = {"DayPulse", DP_VERSION, "ESP32-S3", touchResistive() ? "Guition JC4827W543R" : "Guition JC4827W543C"};
    improvResult(0x03, s, 4);
  } else if (cmd == 0x04) {
    int k = WiFi.scanNetworks();
    for (int i = 0; i < k && i < 20; i++) {
      String r = String(WiFi.RSSI(i)), ss = WiFi.SSID(i);
      const char *s[] = {ss.c_str(), r.c_str(), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "NO" : "YES"};
      improvResult(0x04, s, 3);
    }
    WiFi.scanDelete();
    improvResult(0x04, nullptr, 0);
  }
}

static void textCommand(String line) {
  line.trim();
  if (line.startsWith("DPSET ")) {
    JsonDocument doc;
    if (deserializeJson(doc, line.substring(6))) { Serial.println("DPERR bad json"); return; }
    bool binChanged = settingsFromJson(doc.as<JsonObjectConst>());
    saveSettings();
    if (binChanged) { lockData(); D.outDay = 0; D.doneDay = 0; for (auto &b : D.bin) b.next = 0; unlockData(); requestSync(true, false); }
    Serial.println("DPOK");
  } else if (line == "DPGET") {
    JsonDocument doc; stateJson(doc);
    Serial.print("DPSTATE "); serializeJson(doc, Serial); Serial.println();
  } else if (line == "DPCAL") { gCalibrate = true; Serial.println("DPOK"); }
  else if (line == "DPSYNC") { requestSync(true, true); Serial.println("DPOK"); }
  else if (line == "DPREBOOT") { Serial.println("DPOK"); delay(200); ESP.restart(); }
}

static void serialPoll() {
  static uint8_t b[600]; static int n = 0;
  static const char *IMP = "IMPROV";
  while (Serial.available()) {
    uint8_t c = Serial.read();
    if (n >= (int)sizeof b) n = 0;
    b[n++] = c;
    if (n <= 6 && memcmp(b, IMP, n) == 0) continue;  // could be an Improv frame
    if (n >= 9 && memcmp(b, IMP, 6) == 0) {
      if (n >= 9 + b[8] + 1) { improvFrame(b, n); n = 0; }
      continue;
    }
    if (c == '\n' || c == '\r') { b[n - 1] = 0; if (n > 1) textCommand(String((char *)b)); n = 0; }
  }
}

// =============== Wi-Fi ===============
static void startAp() {
  if (apOn) return;
  uint8_t mac[6]; WiFi.macAddress(mac);
  snprintf(ST.apName, sizeof ST.apName, "DayPulse-%02X%02X", mac[4], mac[5]);
  WiFi.mode(ssid.length() ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(ST.apName, AP_PASSWORD[0] ? AP_PASSWORD : nullptr);
  dns.start(53, "*", WiFi.softAPIP());
  apOn = true;
  Serial.printf("[wifi] setup hotspot %s\n", ST.apName);
}
static void stopAp() {
  if (!apOn) return;
  dns.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); apOn = false;
}

void netBegin() {
  WiFi.persistent(false);
  WiFi.setHostname(S.host);
  if (ssid.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());
    staStartMs = millis();
  } else startAp();
  configTzTime(S.tz, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  webBegin();
  wantUpd = S.updCheck;  // check once at start-up, then daily
  xTaskCreatePinnedToCore(syncTask, "sync", 16384, nullptr, 1, nullptr, 0);
}

void netLoop() {
  static bool was = false;
  static uint32_t lastTry = 0;
  bool up = WiFi.status() == WL_CONNECTED;
  if (up != was) {
    was = up; ST.wifi = up; gRedraw = true;
    if (up) {
      snprintf(ST.ip, sizeof ST.ip, "%s", WiFi.localIP().toString().c_str());
      Serial.printf("[wifi] connected %s  http://%s.local\n", ST.ip, S.host);
      MDNS.end(); MDNS.begin(S.host); MDNS.addService("http", "tcp", 80);
      NBNS.end(); NBNS.begin(S.host);  // Windows: http://daypulse/
      if (apOn) { delay(1500); stopAp(); }  // let the setup page see the result first
    } else Serial.println("[wifi] disconnected");
  }
  if (!up && ssid.length()) {
    if (!apOn && millis() - staStartMs > 90000) startAp();  // can't reach the saved Wi-Fi: offer setup too
    if (millis() - lastTry > 30000 && millis() - staStartMs > 20000) { lastTry = millis(); WiFi.reconnect(); }
  }
  ST.setupMode = apOn && !up;
  ST.apOn = apOn;
  static uint32_t lastInfo = 0;
  if (millis() - lastInfo > 1000) {
    lastInfo = millis();
    ST.rssi = up ? WiFi.RSSI() : 0;
    snprintf(ST.ssid, sizeof ST.ssid, "%s", ssid.c_str());
    if (!up && apOn) snprintf(ST.ip, sizeof ST.ip, "192.168.4.1");
    snprintf(ST.mac, sizeof ST.mac, "%s", WiFi.macAddress().c_str());
    snprintf(ST.ver, sizeof ST.ver, "%s", DP_VERSION);
    snprintf(ST.host, sizeof ST.host, "%s", S.host);
    ST.resistive = touchResistive();
    ST.uptime = millis() / 1000;
    ST.heapKB = ESP.getFreeHeap() / 1024;
    ST.psramKB = ESP.getFreePsram() / 1024;
  }
  Now n; ST.timeOk = nowLocal(n);
  if (apOn) dns.processNextRequest();
  web.handleClient();
  serialPoll();
}
