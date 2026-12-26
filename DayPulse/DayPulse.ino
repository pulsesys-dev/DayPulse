// DayPulse - bin night, public holidays and school terms on a Guition JC4827W543 (C or R).
// Pulse Systems. Board: ESP32-S3, 4MB flash, OPI PSRAM. See README.md for building and flashing.
#include <Arduino.h>
#include "config.h"
#include "board.h"
#include "gfx.h"
#include "ui.h"
#include "net.h"
#include "audio.h"

static uint16_t *fb[2], *comp;
static int LW = LCD_W, LH = LCD_H, rot = 0;
static Ui ui;
static uint32_t lastTouchMs = 0, lastDrawMs = 0, wakeUntil = 0;
static uint8_t curBright = 255;

static void applyRotation() {
  rot = S.rotation & 3;
  boardLogicalSize(rot, LW, LH);
}

static void render(uint16_t *b) {
  Gfx g; g.attach(b, LW, LH);
  ui.ms = millis();
  Now n;
  bool ok = nowLocal(n);
  if (gOtaPct >= 0) Ui::drawMessage(g, "Updating", "Installing new firmware...", "Don't unplug DayPulse", gOtaPct);
  else if (ST.setupMode) Ui::drawSetup(g, ST);
  else if (!ok) Ui::drawMessage(g, "DayPulse", ST.wifi ? "Setting the clock..." : "Connecting to Wi-Fi...", ST.wifi ? ST.ip : nullptr);
  else { lockData(); ui.draw(g, D, S, n, ST); unlockData(); }
}

static void show() { render(fb[0]); boardFlush(fb[0], rot); lastDrawMs = millis(); gRedraw = false; }

void showOtaProgress(int pct) {  // called from the upload handler
  static int last = -10;
  if (pct - last < 3 && pct < 100) return;
  last = pct; show();
}

// slide the new page in: dir > 0 from the right
static void slide(int dir) {
  render(fb[1]);
  const int steps = 7;
  for (int k = 1; k <= steps; k++) {
    float t = (float)k / steps; t = 1 - (1 - t) * (1 - t) * (1 - t);
    int off = (int)(LW * t);
    for (int y = 0; y < LH; y++) {
      uint16_t *o = fb[0] + y * LW, *n = fb[1] + y * LW, *c = comp + y * LW;
      if (dir > 0) { memcpy(c, o + off, (LW - off) * 2); memcpy(c + LW - off, n, off * 2); }
      else { memcpy(c, n + LW - off, off * 2); memcpy(c + off, o, (LW - off) * 2); }
    }
    boardFlush(comp, rot);
  }
  uint16_t *t = fb[0]; fb[0] = fb[1]; fb[1] = t;
  lastDrawMs = millis(); gRedraw = false;
}

// ---------------- brightness ----------------
static void updateBacklight() {
  Now n;
  uint8_t b = S.bright;
  if (nowLocal(n)) {
    int h = n.min / 60;
    bool night = S.nightFrom > S.nightTo ? (h >= S.nightFrom || h < S.nightTo) : (h >= S.nightFrom && h < S.nightTo);
    if (night && millis() > wakeUntil) b = S.nightBright;
  }
  if (b != curBright) { boardBacklight(b); curBright = b; }
}

// ---------------- touch calibration (resistive boards) ----------------
static void calibrate() {
  const int sx[3] = {40, LCD_W - 40, LCD_W / 2}, sy[3] = {40, LCD_H / 2, LCD_H - 34};
  int rx[3], ry[3];
  boardBacklight(S.bright < 40 ? 40 : S.bright);
  for (int i = 0; i < 3; i++) {
    int lx, ly; panelToLogical(rot, sx[i], sy[i], lx, ly);
    Gfx g; g.attach(fb[0], LW, LH); Ui::drawCalib(g, i, lx, ly); boardFlush(fb[0], rot);
    int a, b;
    while (touchReadRaw(a, b)) delay(20);  // wait for release
    delay(250);
    while (!touchReadRaw(a, b)) delay(10);
    delay(60);
    long ax = 0, ay = 0; int k = 0;
    uint32_t t0 = millis();
    while (millis() - t0 < 400) { if (touchReadRaw(a, b)) { ax += a; ay += b; k++; } delay(10); }
    if (!k) { i--; continue; }
    rx[i] = ax / k; ry[i] = ay / k;
    Serial.printf("[cal] point %d: raw %d,%d\n", i, rx[i], ry[i]);
  }
  float c[6];
  if (calSolve(sx, sy, rx, ry, c)) { touchSetCal(c); saveCal(c); ui.showToast("Touch calibrated"); }
  int a, b; while (touchReadRaw(a, b)) delay(20);
  curBright = 255; gRedraw = true;
}

// ---------------- timer + alarm ----------------
static void timerTick() {
  uint32_t now = millis();
  if (ui.tm.running && ui.tm.remaining(now) == 0) {
    ui.tm.running = false; ui.tm.ringing = true; ui.tm.ringSince = now;
    wakeUntil = now + 300000;  // full brightness while ringing
    audioVolume(S.volume); audioPlay(S.tune, true);
    Serial.println("[timer] time's up");
    gRedraw = true;
  }
  if (ui.tm.ringing && now - ui.tm.ringSince > 300000 && audioPlaying()) audioStop();  // give up after 5 minutes
  // a chime when bin night starts
  static int lastBin = -1;
  Now n;
  if (nowLocal(n)) {
    lockData(); int st = binView(D, S, n).st; unlockData();
    if (lastBin >= 0 && st == BS_NIGHT && lastBin != BS_NIGHT && S.binChime && !ui.tm.ringing) { audioVolume(S.volume); audioPlay(TUNE_CHIME, false); wakeUntil = millis() + 60000; }
    lastBin = st;
  }
}

void timerApi(const String &a, long sec) {  // from the web page
  uint32_t now = millis();
  if (a == "start") { ui.tm.reset(); if (sec > 0) ui.tm.setSec = sec; ui.tm.start(now); }
  else if (a == "pause" && ui.tm.running) ui.tm.pause(now);
  else if (a == "resume" && ui.tm.paused) ui.tm.start(now);
  else if (a == "reset") ui.tm.reset();
  else if (a == "add") ui.tm.add(sec, now);
  else if (a == "stop" && ui.tm.ringing) { ui.tm.ringing = false; audioStop(); }
  else if (a == "preview") { audioVolume(S.volume); audioPlay(S.tune, false); }
  gRedraw = true;
}
void timerState(JsonObject o) {
  o["running"] = ui.tm.running; o["paused"] = ui.tm.paused; o["ringing"] = ui.tm.ringing;
  o["left"] = ui.tm.remaining(millis()) / 1000; o["set"] = ui.tm.setSec;
}

// ---------------- acting on touches ----------------
static void handleAct(int r, TouchEv ev) {
  switch (r) {
    case UA_SAVE_DATA: saveData(); show(); break;
    case UA_PAGE: slide(ev == T_SWIPE_R ? -1 : 1); break;
    case UA_SETTINGS:
      saveSettings();
      touchSetMirror(S.touchMirrorX, S.touchMirrorY);
      if ((S.rotation & 3) != rot) applyRotation();
      curBright = 255; updateBacklight();
      show(); break;
    case UA_SYNC: requestSync(true, true); show(); break;
    case UA_CAL: calibrate(); show(); break;
    case UA_REBOOT: { Gfx g; g.attach(fb[0], LW, LH); Ui::drawMessage(g, "Restarting", "See you in a sec", nullptr); boardFlush(fb[0], rot); delay(500); ESP.restart(); }
    case UA_TIMER: show(); break;
    case UA_ALARM_STOP: audioStop(); curBright = 255; updateBacklight(); show(); break;
    case UA_PREVIEW: saveSettings(); audioVolume(S.volume); audioPlay(S.tune, false); show(); break;
    case UA_UPDATE: ST.updPrompt = false; installUpdate(); show(); break;
    case UA_UPDATE_IGNORE: snprintf(S.ignoreVer, sizeof S.ignoreVer, "%s", ST.updVer); saveSettings(); ST.updPrompt = false;
      ui.showToast("Ignored. You'll hear about the next one."); show(); break;
    case UA_UPDATE_LATER: ST.updPrompt = false; ui.showToast("Install it later from Settings"); show(); break;
    case UA_UPDATE_CHECK: requestUpdateCheck(); show(); break;
    case UA_REDRAW: show(); break;
    default: break;
  }
}

// ---------------- gestures ----------------
static void pollTouch() {
  static bool down = false, longDone = false;
  static int sx, sy, lx, ly;
  static uint32_t t0;
  int nx, ny;
  bool p = touchRead(nx, ny);
  if (p) {
    int x, y; panelToLogical(rot, nx, ny, x, y);
    if (!down) { down = true; longDone = false; sx = lx = x; sy = ly = y; t0 = millis(); }
    else { lx = x; ly = y; }
    lastTouchMs = millis();
    int dx = lx - sx, dy = ly - sy;
    if (!longDone && millis() - t0 > 800 && dx * dx + dy * dy < 400) {
      longDone = true;
      if (curBright != S.bright && millis() > wakeUntil) return;
      Now n;
      if (nowLocal(n)) { lockData(); int r = ui.touch(T_LONG, sx, sy, D, S, n, ST, LW, LH); unlockData(); handleAct(r ? r : UA_REDRAW, T_LONG); }
    }
    return;
  }
  if (!down) return;
  down = false;
  if (longDone) return;
  // a tap while dimmed at night just wakes the screen
  bool dimmed = curBright < S.bright && millis() > wakeUntil;
  wakeUntil = millis() + 30000;
  if (dimmed) { updateBacklight(); return; }
  int dx = lx - sx, dy = ly - sy;
  TouchEv ev = T_TAP;
  if (abs(dx) > 50 && abs(dx) > abs(dy) * 3 / 2) ev = dx < 0 ? T_SWIPE_L : T_SWIPE_R;
  else if (abs(dy) > 50 && abs(dy) > abs(dx) * 3 / 2) ev = dy < 0 ? T_SWIPE_U : T_SWIPE_D;
  Now n;
  if (!nowLocal(n) || ST.setupMode) return;
  lockData();
  int r = ui.touch(ev, sx, sy, D, S, n, ST, LW, LH);
  unlockData();
  handleAct(r, ev);
}

// ---------------- main ----------------
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\nDayPulse %s\n", DP_VERSION);
  for (int i = 0; i < 2; i++) fb[i] = (uint16_t *)heap_caps_malloc(LCD_W * LCD_H * 2, MALLOC_CAP_SPIRAM);
  comp = (uint16_t *)heap_caps_malloc(LCD_W * LCD_H * 2, MALLOC_CAP_SPIRAM);
  if (!fb[0] || !fb[1] || !comp) Serial.println("[mem] PSRAM missing: build with OPI PSRAM enabled");
  storeBegin();
  applyRotation();
  boardBegin(S.invert);
  touchSetMirror(S.touchMirrorX, S.touchMirrorY);
  show();
  boardBacklight(S.bright); curBright = S.bright;
  if (touchResistive()) {
    float c[6];
    if (loadCal(c)) touchSetCal(c);
    // no calibration yet, or a finger held on the screen at start-up: calibrate
    int a, b; uint32_t t0 = millis(); bool held = touchReadRaw(a, b);
    while (held && millis() - t0 < 3000) { delay(50); held = touchReadRaw(a, b); }
    if (!touchHasCal() || held) calibrate();
  }
  audioBegin();
  audioVolume(S.volume);
  netBegin();
  show();
}

void loop() {
  netLoop();
  if (gInstall) { gInstall = false; ST.updPrompt = false; installUpdate(); }
  if (gCalibrate) { gCalibrate = false; if (touchResistive()) calibrate(); }
  if (gRotationChanged) { gRotationChanged = false; applyRotation(); gRedraw = true; }
  pollTouch();
  static bool wasWifi = false;
  if (ST.wifi != wasWifi) {
    wasWifi = ST.wifi;
    char t[48];
    if (ST.wifi) snprintf(t, sizeof t, "Wi-Fi connected: %s", ST.ip); else snprintf(t, sizeof t, "Wi-Fi lost. Reconnecting...");
    ui.ms = millis(); ui.showToast(t, 6000);
  }
  timerTick();
  if (S.homeAfter && ui.page != PG_CLOCK && !ui.tm.ringing && millis() - lastTouchMs > S.homeAfter * 1000UL) {
    ui.page = PG_CLOCK; ui.calOffset = 0; ui.selDay = 0; slide(-1);
  }
  // pulse the bin-night panel; otherwise once a second
  bool anim = ui.tm.ringing && millis() - ui.tm.ringSince < 300000;  // slow flash
  if (!anim && !ST.setupMode) {
    Now n;
    if (nowLocal(n)) { lockData(); anim = binView(D, S, n).st == BS_NIGHT; unlockData(); }  // pulsing panel / top-bar pill
  }
  uint32_t every = anim ? 70 : 1000;
  if (gRedraw || millis() - lastDrawMs >= every) show();
  static uint32_t lastBl = 0;
  if (millis() - lastBl > 1000) { lastBl = millis(); updateBacklight(); }
  delay(anim ? 1 : 12);
}
