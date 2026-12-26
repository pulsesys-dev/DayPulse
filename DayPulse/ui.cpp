#include "ui.h"
#include "fonts.h"
#include "quips.h"
#include "qrcodegen.h"
#include <time.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

// ---------- palette ----------
static const uint16_t BG = RGB(11, 14, 19);
static const uint16_t CARD = RGB(23, 28, 37);
static const uint16_t LINE = RGB(38, 45, 58);
static const uint16_t TXT = RGB(236, 239, 244);
static const uint16_t MUTED = RGB(136, 147, 163);
static const uint16_t DIM = RGB(80, 90, 105);
static const uint16_t ACCENT = RGB(0, 196, 170);
static const uint16_t HOL = RGB(240, 84, 96);
static const uint16_t SCHOOL = RGB(92, 142, 255);
static const uint16_t AMBER = RGB(255, 176, 32);
static const uint16_t OKGREEN = RGB(46, 204, 113);
static const uint16_t LID[BIN_COUNT] = {RGB(214, 48, 49), RGB(255, 205, 0), RGB(122, 204, 52)};
static const uint16_t BODY = RGB(28, 84, 52);
static const char *BIN_NAME[BIN_COUNT] = {"General", "Recycling", "Green"};

struct R { int x, y, w, h; bool hit(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; } };

// ---------- helpers ----------
static void binIcon(Gfx &g, float x, float y, float h, uint16_t lid, uint16_t body = BODY) {
  float w = h * 0.70f;
  float lidH = h * 0.14f;
  // body: slightly tapered
  g.fillTrap(y + lidH, y + h * 0.92f, x + w * 0.06f, x + w * 0.94f, x + w * 0.14f, x + w * 0.86f, body);
  // ribs
  for (int i = 1; i <= 2; i++) {
    float rx = x + w * (0.18f + 0.32f * i - 0.16f);
    g.line(rx, y + lidH + h * 0.12f, rx + (i == 1 ? 1.f : -1.f) * h * 0.02f, y + h * 0.80f, h * 0.035f, mix565(body, 0, 90));
  }
  // lid + handle
  g.fillRound((int)(x - w * 0.02f), (int)y, (int)(w * 1.04f), (int)(lidH + 1), (int)(lidH * 0.45f), lid);
  g.fillRound((int)(x + w * 0.80f), (int)(y - lidH * 0.45f), (int)(w * 0.14f), (int)(lidH * 0.7f), 2, lid);
  // wheels
  g.fillCircle(x + w * 0.24f, y + h * 0.93f, h * 0.07f, RGB(20, 20, 20));
  g.fillCircle(x + w * 0.76f, y + h * 0.93f, h * 0.07f, RGB(20, 20, 20));
}

static void maskText(uint8_t m, char *out, int n) {
  out[0] = 0;
  for (int i = 0; i < BIN_COUNT; i++) if (m & (1 << i)) {
    if (out[0]) strncat(out, " + ", n - strlen(out) - 1);
    strncat(out, BIN_NAME[i], n - strlen(out) - 1);
  }
}

static void fmtCountdown(long s, char *o, int n) {
  if (s < 0) s = 0;
  long m = (s + 59) / 60, h = m / 60, d = h / 24;
  if (d >= 1) snprintf(o, n, "%ldd %ldh", d, h % 24);
  else if (h >= 1) snprintf(o, n, "%ldh %ldm", h, m % 60);
  else snprintf(o, n, "%ldm", m);
}

static void fmtIn(int days, char *o, int n) {
  if (days <= 0) snprintf(o, n, "Today");
  else if (days == 1) snprintf(o, n, "Tomorrow");
  else if (days < 7) snprintf(o, n, "in %d days", days);
  else if (days < 21) snprintf(o, n, "in %d days", days);
  else snprintf(o, n, "in %d weeks", (days + 3) / 7);
}

static void fmtTime(const Now &now, const Settings &s, char *o, int n) {
  int h = now.min / 60, m = now.min % 60;
  if (s.clock24) snprintf(o, n, "%02d:%02d", h, m);
  else snprintf(o, n, "%d:%02d %s", (h + 11) % 12 + 1, m, h < 12 ? "am" : "pm");
}

static void bigText(Gfx &g, int cx, int y, const char *t, uint16_t c, int maxW) {
  g.text(g.textW(C44, t) <= maxW ? C44 : C30, cx, y, t, c, CENTER);
}

// a line that drops to the smaller font rather than getting cut off
static void subText(Gfx &g, int cx, int y, const char *t, uint16_t c, int maxW) {
  g.textFit(g.textW(F18, t) <= maxW ? F18 : F14, cx, y, t, c, maxW, CENTER);
}

static void card(Gfx &g, const R &r, uint16_t c = CARD) { g.fillRound(r.x, r.y, r.w, r.h, 12, c); }

static void label(Gfx &g, int x, int y, const char *t, uint16_t c) {  // spaced capitals
  for (; *t; t++) { char b[2] = {*t, 0}; x += g.text(F14, x, y, b, c) + 1; }
}

static int wifiBars(int rssi) { return rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -75 ? 2 : 1; }
static void barsIcon(Gfx &g, int x, int base, int n, int scale, uint16_t on) {  // x = left edge
  for (int i = 0; i < 4; i++) {
    int h = (4 + i * 3) * scale / 2;
    g.fillRound(x + i * 5 * scale / 2, base - h, 3 * scale / 2, h, 1, i < n ? on : DIM);
  }
}
static const char *signalWord(int rssi) { return rssi >= -55 ? "excellent" : rssi >= -67 ? "good" : rssi >= -75 ? "fair" : "weak"; }

// Wi-Fi status at the right of the header, ending at xr. Returns its left edge.
static int wifiStatus(Gfx &g, int xr, const UiStatus &st, bool portrait) {
  int x = xr;
  if (st.wifi) {
    int n = wifiBars(st.rssi);
    x -= 18; barsIcon(g, x, 20, n, 2, n <= 1 ? AMBER : ACCENT);
    if (!portrait && st.ssid[0]) { x -= 6; char b[40]; snprintf(b, sizeof b, "%s", st.ssid); x -= g.textFit(F14, x, 20, b, MUTED, 110, RIGHT); }
  } else if (st.apOn) {
    x -= g.text(F14, x, 20, portrait ? "Hotspot" : "Hotspot on", AMBER, RIGHT);
  } else {
    x -= 18; barsIcon(g, x, 20, 0, 2, DIM);
    g.line((float)x - 1, 6, (float)x + 17, 21, 2, HOL);
    if (!portrait) { x -= 6; x -= g.text(F14, x, 20, "No Wi-Fi", HOL, RIGHT); }
  }
  if (st.syncing) { x -= 10; g.fillCircle((float)x, 15, 3, ACCENT); x -= 4; if (!portrait) x -= g.text(F14, x - 4, 20, "Syncing", ACCENT, RIGHT) + 4; }
  return x;
}

static void fmtTimer(uint32_t ms, char *o, int n) {
  uint32_t t = (ms + 999) / 1000;
  if (t >= 3600) snprintf(o, n, "%lu:%02lu:%02lu", (unsigned long)(t / 3600), (unsigned long)(t / 60 % 60), (unsigned long)(t % 60));
  else snprintf(o, n, "%lu:%02lu", (unsigned long)(t / 60), (unsigned long)(t % 60));
}

static bool binDue(const BinView &v) { return v.st == BS_NIGHT || v.st == BS_BRINGIN; }

// small timer icon
static void timerIcon(Gfx &g, float cx, float cy, float r, uint16_t c) {
  g.ring(cx, cy, r, 1.8f, c);
  g.fillRect((int)(cx - r * 0.35f), (int)(cy - r - 3.5f), (int)(r * 0.7f) + 1, 2, c);
  g.line(cx, cy, cx, cy - r * 0.55f, 1.6f, c);
  g.line(cx, cy, cx + r * 0.4f, cy + r * 0.15f, 1.6f, c);
}

// Top bar. On the clock page the date and time are left out (they're shown big).
// When space runs short: shorter date, Wi-Fi bars without the name, then no date, then no Wi-Fi.
static void header(Gfx &g, Ui &ui, Data &d, const Settings &s, const Now &now, const UiStatus &st, bool portrait, bool dateTime) {
  char dl[40], ds[24], t[16], tt[16];
  int y, m, dd; ymd(now.day, y, m, dd);
  ui.binPillX0 = ui.binPillX1 = ui.tmPillX0 = ui.tmPillX1 = 0;
  BinView v = binView(d, s, now);
  bool binPill = st.timeOk && binDue(v) && ui.page != PG_CLOCK && ui.page != PG_HOME;
  bool tmPill = ui.tm.active() && ui.page != PG_TIMER && ui.page != PG_CLOCK;
  bool night = v.st == BS_NIGHT;
  const char *binLbl = night ? "BIN NIGHT" : "BINS IN";
  fmtTimer(ui.tm.remaining(ui.ms), tt, sizeof tt);
  int binW = binPill ? g.textW(F14, binLbl) + 34 : 0, tmW = tmPill ? g.textW(F14, tt) + 32 : 0;
  int pills = binW + tmW + (binPill ? 8 : 0) + (tmPill ? 8 : 0);
  // right side
  int timeW = 0;
  if (dateTime && st.timeOk) { fmtTime(now, s, t, sizeof t); timeW = g.textW(F18, t) + 12; }
  int wifiFull, wifiSmall;
  if (st.wifi) { wifiSmall = 18; wifiFull = 18 + (st.ssid[0] ? 6 + (g.textW(F14, st.ssid) < 110 ? g.textW(F14, st.ssid) : 110) : 0); }
  else if (st.apOn) { wifiSmall = g.textW(F14, "Hotspot"); wifiFull = g.textW(F14, "Hotspot on"); }
  else { wifiSmall = 18; wifiFull = 24 + g.textW(F14, "No Wi-Fi"); }
  if (st.syncing) { wifiFull += 14 + (portrait ? 0 : g.textW(F14, "Syncing") + 4); wifiSmall += 14; }
  if (portrait) wifiFull = wifiSmall;
  // left side: date options
  if (!st.timeOk) { snprintf(dl, sizeof dl, "DayPulse"); snprintf(ds, sizeof ds, "DayPulse"); }
  else {
    snprintf(dl, sizeof dl, "%s %d %s", wdLong(weekday(now.day)), dd, monLong(m));
    snprintf(ds, sizeof ds, "%s %d %s", wdShort(weekday(now.day)), dd, monShort(m));
  }
  if (portrait) snprintf(dl, sizeof dl, "%s", ds);
  const char *dateOpt[3] = {dl, ds, ""};
  int wifiOpt[3] = {wifiFull, wifiSmall, 0};
  int room = g.W - 12 - timeW;
  const char *date = ""; int wifiW = 0;
  bool done = false;
  static const int order[][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {2, 1}, {1, 2}, {2, 2}};
  for (auto &o : order) {
    const char *dt = dateTime ? dateOpt[o[0]] : "";
    int dw = dt[0] ? g.textW(F18, dt) + 12 : 0;
    if (12 + dw + pills + wifiOpt[o[1]] + 4 <= room) { date = dt; wifiW = wifiOpt[o[1]]; done = true; break; }
  }
  if (!done) { date = ""; wifiW = 0; }
  int x = 12;
  if (date[0]) x += g.text(F18, x, 22, date, TXT) + 12;
  if (binPill) {
    float pulse = 0.5f + 0.5f * sinf(ui.ms / 450.f);
    uint16_t bg = night ? mix565(RGB(120, 72, 0), AMBER, (uint8_t)(140 + 115 * pulse)) : SCHOOL;
    g.fillRound(x, 5, binW, 22, 11, bg);
    binIcon(g, (float)x + 8, 9, 14, night ? LID[BIN_RECYCLE] : RGB(255, 255, 255), RGB(20, 20, 20));
    g.text(F14, x + 24, 21, binLbl, night ? RGB(30, 20, 0) : RGB(255, 255, 255));
    ui.binPillX0 = x; ui.binPillX1 = x + binW; x += binW + 8;
  }
  if (tmPill) {
    g.fillRound(x, 5, tmW, 22, 11, ui.tm.running ? RGB(0, 80, 70) : LINE);
    timerIcon(g, x + 12.f, 16.5f, 6, ui.tm.running ? ACCENT : MUTED);
    g.text(F14, x + 24, 21, tt, ui.tm.running ? TXT : MUTED);
    ui.tmPillX0 = x; ui.tmPillX1 = x + tmW; x += tmW + 8;
  }
  if (timeW) g.text(F18, g.W - 12, 22, t, TXT, RIGHT);
  if (wifiW) wifiStatus(g, g.W - 12 - timeW, st, wifiW != wifiFull || portrait);
}

static void dots(Gfx &g, int page) {
  int cx = g.W / 2, y = g.H - 7;
  for (int i = 0; i < PG_COUNT; i++) {
    float x = cx + (i - (PG_COUNT - 1) / 2.f) * 14.f;
    if (i == page) g.fillRound((int)x - 7, y - 3, 14, 6, 3, TXT);
    else g.fillCircle(x, (float)y, 2.5f, DIM);
  }
}

static void checkMark(Gfx &g, float cx, float cy, float r, uint16_t c, uint16_t fg) {
  g.fillCircle(cx, cy, r, c);
  g.line(cx - r * 0.45f, cy + r * 0.02f, cx - r * 0.12f, cy + r * 0.34f, r * 0.17f, fg);
  g.line(cx - r * 0.12f, cy + r * 0.34f, cx + r * 0.48f, cy - r * 0.32f, r * 0.17f, fg);
}

// ---------- layout ----------
struct HomeLayout { R bin, hol, sch; };
static HomeLayout homeLayout(int W, int H) {
  HomeLayout L;
  if (H > W) { L.bin = {10, 36, W - 20, 248}; L.hol = {10, 292, W - 20, 84}; L.sch = {10, 384, W - 20, 84}; }
  else { L.bin = {10, 36, 272, 220}; L.hol = {290, 36, W - 300, 106}; L.sch = {290, 150, W - 300, 106}; }
  return L;
}

// ---------- home ----------
static void binIcons(Gfx &g, uint8_t mask, int cx, int y, int h, uint16_t txt, bool names) {
  int n = 0; for (int i = 0; i < BIN_COUNT; i++) if (mask & (1 << i)) n++;
  if (!n) return;
  int slot = (int)(h * 0.70f) + (names ? 46 : 14);
  int x = cx - (n * slot - (slot - (int)(h * 0.70f))) / 2;
  for (int i = 0; i < BIN_COUNT; i++) if (mask & (1 << i)) {
    binIcon(g, (float)x, (float)y, (float)h, LID[i]);
    if (names) g.text(F14, x + (int)(h * 0.35f), y + h + 16, BIN_NAME[i], txt, CENTER);
    x += slot;
  }
}

static int countdownKind(long secs, uint8_t mask, uint32_t ms) {
  if ((ms / 8000) % 4 == 3) {
    if (mask & (1 << BIN_GREEN)) return Q_GREEN;
    if (mask & (1 << BIN_RECYCLE)) return Q_RECYCLE;
  }
  long h = secs / 3600;
  return h < 3 ? Q_FINAL : h < 24 ? Q_TOMORROW : h < 72 ? Q_SOON : Q_RELAXED;
}
static bool jokeTurn(const Settings &s, uint32_t ms) { return s.style && (ms / 8000) % 2 == 1; }

static void drawBinPanel(Gfx &g, const R &r, Data &d, const Settings &s, const Now &now, uint32_t ms) {
  BinView v = binView(d, s, now);
  int cx = r.x + r.w / 2;
  char b[64], t[32];
  bool portrait = g.H > g.W;
  if (v.st == BS_NONE) {
    card(g, r);
    binIcon(g, cx - 21, r.y + 40, 60, DIM, LINE);
    g.text(C30, cx, r.y + 138, "No bin days yet", TXT, CENTER);
    g.text(F14, cx, r.y + 166, s.binSrc == SRC_GOLDCOAST && !s.addr[0] ? "Add your address on the" : "Waiting for the council...", MUTED, CENTER);
    snprintf(b, sizeof b, "settings page: %s.local", s.host);
    if (s.binSrc == SRC_GOLDCOAST && !s.addr[0]) g.text(F14, cx, r.y + 186, b, MUTED, CENTER);
    return;
  }
  int dl = v.day - now.day;
  fmtDay(v.day, t, sizeof t, true);
  if (v.st == BS_COUNTDOWN) {
    card(g, r);
    label(g, r.x + 18, r.y + 28, "BIN NIGHT IN", MUTED);
    fmtCountdown(v.secsLeft, b, sizeof b);
    if (g.textW(C72, b) <= r.w - 24) g.text(C72, cx, r.y + (portrait ? 104 : 98), b, TXT, CENTER);
    else g.text(C44, cx, r.y + (portrait ? 96 : 90), b, TXT, CENTER);
    int iy = r.y + (portrait ? 124 : 112);
    binIcons(g, v.mask, cx, iy, portrait ? 56 : 46, MUTED, true);
    maskText(v.mask, b, sizeof b);
    char line[64];
    snprintf(line, sizeof line, "Collection %s", dl == 1 ? "tomorrow" : t);
    if (dl == 1) snprintf(line, sizeof line, "Collection tomorrow, %s", t);
    const char *q = jokeTurn(s, ms) ? quipAt(countdownKind(v.secsLeft, v.mask, ms), s.style, ms) : nullptr;
    subText(g, cx, r.y + r.h - 16, q ? q : line, q ? ACCENT : TXT, r.w - 20);
    return;
  }
  if (v.st == BS_NIGHT) {
    float pulse = 0.5f + 0.5f * sinf(ms / 450.f);
    g.fillRound(r.x, r.y, r.w, r.h, 12, mix565(RGB(120, 72, 0), AMBER, (uint8_t)(150 + 105 * pulse)));
    g.strokeRound(r.x, r.y, r.w, r.h, 12, 3, mix565(AMBER, TXT, (uint8_t)(255 * pulse)));
    uint16_t ink = RGB(30, 20, 0);
    const char *ttl = s.style ? quipAt(Q_NIGHT_TITLE, s.style, ms, 4000) : "IT'S BIN NIGHT";
    int sk = now.day == v.day ? Q_MIDNIGHT : (now.min >= 21 * 60 ? Q_LATE : Q_NIGHT_SUB);
    const char *sub = s.style ? quipAt(sk, s.style, ms, 6000) : "Put the bins out";
    bigText(g, cx, r.y + 52, ttl, ink, r.w - 20);
    subText(g, cx, r.y + 78, sub, ink, r.w - 16);
    binIcons(g, v.mask, cx, r.y + (portrait ? 100 : 92), portrait ? 66 : 58, ink, true);
    g.text(F18, cx, r.y + r.h - 16, "Tap here when they're out", ink, CENTER);
    return;
  }
  if (v.st == BS_OUT) {
    g.fillRound(r.x, r.y, r.w, r.h, 12, RGB(16, 52, 40));
    checkMark(g, (float)cx, (float)(r.y + 58), 32, OKGREEN, RGB(16, 52, 40));
    bigText(g, cx, r.y + 134, s.style ? quipAt(Q_OUT_TITLE, s.style, ms, 6000) : "Bins are out", TXT, r.w - 20);
    snprintf(b, sizeof b, "Collection %s", dl <= 0 ? "today" : dl == 1 ? "tomorrow" : t);
    g.text(F18, cx, r.y + 162, b, MUTED, CENTER);
    maskText(v.mask, b, sizeof b);
    const char *q = jokeTurn(s, ms) ? quipAt(Q_OUT_SUB, s.style, ms) : nullptr;
    g.textFit(F14, cx, r.y + 184, q ? q : b, q ? ACCENT : MUTED, r.w - 20, CENTER);
    g.text(F14, cx, r.y + r.h - 12, "Hold to undo", DIM, CENTER);
    return;
  }
  // bring in
  g.fillRound(r.x, r.y, r.w, r.h, 12, RGB(22, 40, 70));
  g.strokeRound(r.x, r.y, r.w, r.h, 12, 2, SCHOOL);
  bigText(g, cx, r.y + 52, s.style ? quipAt(Q_IN_TITLE, s.style, ms, 5000) : "BRING THEM IN", TXT, r.w - 20);
  subText(g, cx, r.y + 78, s.style ? quipAt(Q_IN_SUB, s.style, ms, 6000) : "Collection's done", MUTED, r.w - 16);
  binIcons(g, v.mask, cx, r.y + (portrait ? 100 : 92), portrait ? 66 : 58, MUTED, true);
  g.text(F18, cx, r.y + r.h - 16, "Tap here when they're in", TXT, CENTER);
}

static void drawHolidayCard(Gfx &g, const R &r, const Data &d, const Settings &s, const Now &now) {
  card(g, r);
  bool wide = r.w > 220;
  label(g, r.x + 14, r.y + 22, "PUBLIC HOLIDAY", HOL);
  const Holiday *h = holidayOn(d, s, now.day);
  bool today = h != nullptr;
  if (!h) {  // the next full-day holiday (skip Christmas Eve's 6pm part-day here)
    for (int i = 0; i < d.nHol && !h; i++)
      if (d.hol[i].day >= now.day && holidayVisible(d.hol[i], s) && !(d.hol[i].flags & HF_PART)) h = &d.hol[i];
  }
  if (!h) { g.text(F18, r.x + 14, r.y + 52, "No dates yet", MUTED); return; }
  char t[32], in[24];
  fmtDay(h->day, t, sizeof t);
  fmtIn(h->day - now.day, in, sizeof in);
  g.textFit(F22, r.x + 14, r.y + 50, h->name, TXT, r.w - 28);
  g.text(F18, r.x + 14, r.y + 74, t, MUTED);
  if (wide) g.text(F18, r.x + r.w - 14, r.y + 74, today ? "Today!" : in, today ? HOL : TXT, RIGHT);
  else g.text(F18, r.x + 14, r.y + 97, today ? "Today!" : in, today ? HOL : TXT);
}

static void drawSchoolCard(Gfx &g, const R &r, const Data &d, const Now &now) {
  card(g, r);
  bool wide = r.w > 220;
  label(g, r.x + 14, r.y + 22, "SCHOOL", SCHOOL);
  SchoolView v = schoolView(d, now.day);
  char a[48], b[48], c[24];
  if (!v.known) { g.text(F18, r.x + 14, r.y + 52, "Term dates not loaded", MUTED); return; }
  if (v.inTerm) {
    snprintf(a, sizeof a, "Term %d \x7f Week %d", v.term, v.week);
    int left = v.end - now.day;
    if (left == 0) snprintf(b, sizeof b, "Last day of term");
    else { fmtIn(left + 1, c, sizeof c); snprintf(b, sizeof b, "Holidays %s", c); }
    float prog = v.weeks ? (float)v.week / v.weeks : 0;
    g.text(F22, r.x + 14, r.y + 50, a, TXT);
    g.text(F18, r.x + 14, r.y + 74, b, MUTED);
    int bw = wide ? 100 : r.w - 28, bx = wide ? r.x + r.w - 14 - bw : r.x + 14, by = wide ? r.y + 14 : r.y + r.h - 16;
    g.fillRound(bx, by, bw, 6, 3, LINE);
    g.fillRound(bx, by, (int)(bw * prog), 6, 3, SCHOOL);
  } else {
    char t[24]; fmtDay(v.nextStart, t, sizeof t);
    snprintf(b, sizeof b, "Term %d: back %s", v.nextTerm, t);
    fmtIn(v.nextStart - now.day, c, sizeof c);
    g.text(F22, r.x + 14, r.y + 50, "School holidays", TXT);
    if (wide) {
      g.textFit(F18, r.x + 14, r.y + 74, b, MUTED, r.w - 120);
      g.text(F18, r.x + r.w - 14, r.y + 74, c, SCHOOL, RIGHT);
    } else {
      snprintf(b, sizeof b, "Term %d back %s", v.nextTerm, t);
      g.textFit(F14, r.x + 14, r.y + 73, b, MUTED, r.w - 28);
      g.text(F18, r.x + 14, r.y + 97, c, SCHOOL);
    }
  }
}

// ---------- calendar ----------
struct CalLayout { R title, prev, next, grid, info; int rowH, hdrY; };
static CalLayout calLayout(int W, int H) {
  CalLayout L;
  if (H > W) { L.title = {10, 34, W - 20, 34}; L.hdrY = 88; L.grid = {6, 94, W - 12, 300}; L.info = {10, 400, W - 20, 62}; }
  else { L.title = {10, 34, W - 20, 30}; L.hdrY = 80; L.grid = {10, 84, W - 20, 156}; L.info = {10, 242, W - 20, 18}; }
  L.rowH = L.grid.h / 6;
  L.prev = {W - 88, L.title.y - 2, 38, 32};
  L.next = {W - 46, L.title.y - 2, 38, 32};
  return L;
}

static void monthOf(const Now &now, int off, int &y, int &m) {
  int d; ymd(now.day, y, m, d);
  int t = y * 12 + (m - 1) + off;
  y = t / 12; m = t % 12 + 1;
}

static void arrow(Gfx &g, const R &r, bool left) {
  g.fillRound(r.x, r.y, r.w, r.h, 8, CARD);
  float cx = r.x + r.w / 2.f, cy = r.y + r.h / 2.f, s = 6;
  float dx = left ? s * 0.6f : -s * 0.6f;
  g.line(cx + dx, cy - s, cx - dx, cy, 2.6f, TXT);
  g.line(cx - dx, cy, cx + dx, cy + s, 2.6f, TXT);
}

static void drawCalendar(Gfx &g, Ui &ui, const Data &d, const Settings &s, const Now &now) {
  bool portrait = g.H > g.W;
  CalLayout L = calLayout(g.W, g.H);
  int y, m; monthOf(now, ui.calOffset, y, m);
  char b[64];
  snprintf(b, sizeof b, "%s %d", monLong(m), y);
  if (g.textW(C30, b) > L.prev.x - L.title.x - 12) snprintf(b, sizeof b, "%s %d", monShort(m), y);
  int tw = g.text(C30, L.title.x + 4, L.title.y + 24, b, ui.calOffset ? ACCENT : TXT);
  if (ui.calOffset && !portrait) g.text(F14, L.title.x + 14 + tw, L.title.y + 22, "tap for today", DIM);
  arrow(g, L.prev, true); arrow(g, L.next, false);
  static const char *wd[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
  float cw = L.grid.w / 7.f;
  for (int i = 0; i < 7; i++) g.text(F14, (int)(L.grid.x + cw * i + cw / 2), L.hdrY, wd[i], i >= 5 ? DIM : MUTED, CENTER);
  int32_t first = dayNum(y, m, 1);
  int lead = (weekday(first) + 6) % 7;
  int nd = daysInMonth(y, m);
  int rows = (lead + nd + 6) / 7;
  int rh = L.grid.h / rows;
  for (int i = 0; i < rows * 7; i++) {
    int32_t day = first - lead + i;
    int r = i / 7, c = i % 7;
    int x0 = (int)(L.grid.x + cw * c), x1 = (int)(L.grid.x + cw * (c + 1));
    int y0 = L.grid.y + r * rh;
    bool inMonth = day >= first && day < first + nd;
    int dy, dm, dd; ymd(day, dy, dm, dd);
    bool sh = isSchoolHoliday(d, day);
    if (sh && inMonth) {
      // join neighbouring school-holiday days into one band
      bool l = c > 0 && isSchoolHoliday(d, day - 1) && day - 1 >= first, rr = c < 6 && isSchoolHoliday(d, day + 1) && day + 1 < first + nd;
      int bx0 = l ? x0 : x0 + 2, bx1 = rr ? x1 : x1 - 2;
      g.fillRect(bx0, y0 + 2, bx1 - bx0, rh - 4, mix565(BG, SCHOOL, 52));
      if (!l) g.fillRect(bx0, y0 + 2, 2, rh - 4, mix565(BG, SCHOOL, 160));
    }
    float cx = (x0 + x1) / 2.f;
    float ny = y0 + (portrait ? rh * 0.42f : rh * 0.40f);
    const Holiday *h = holidayOn(d, s, day);
    float rad = portrait ? 14.f : 10.5f;
    if (h && inMonth) g.fillCircle(cx, ny, rad, (h->flags & HF_PART) ? mix565(BG, HOL, 110) : HOL);
    if (day == now.day) g.ring(cx, ny, rad + 2.5f, 2.2f, ACCENT);
    if (day == ui.selDay && ui.ms < ui.selUntil) g.ring(cx, ny, rad + 2.5f, 1.5f, TXT);
    snprintf(b, sizeof b, "%d", dd);
    uint16_t col = !inMonth ? LINE : (h ? RGB(255, 255, 255) : (c >= 5 ? MUTED : TXT));
    const Font &f = portrait ? F18 : F14;
    g.text(f, (int)cx, (int)(ny + (portrait ? 6 : 5)), b, col, CENTER);
    if (!inMonth) continue;
    uint8_t mk = binMaskOn(d, s, day);
    if (mk && day >= now.day - 14) {
      int n = 0; for (int k = 0; k < BIN_COUNT; k++) if (mk & (1 << k)) n++;
      float dr = portrait ? 3.2f : 2.4f, sp = dr * 2.8f;
      float sx = cx - (n - 1) * sp / 2, by = y0 + rh - (portrait ? 8.f : 4.5f);
      for (int k = 0; k < BIN_COUNT; k++) if (mk & (1 << k)) { g.fillCircle(sx, by, dr, LID[k]); sx += sp; }
    }
  }
  // info line: selected day, or a legend
  R in = L.info;
  if (ui.selDay && ui.ms < ui.selUntil) {
    char t[32]; fmtDay(ui.selDay, t, sizeof t, portrait);
    const Holiday *h = holidayOn(d, s, ui.selDay);
    uint8_t mk = binMaskOn(d, s, ui.selDay);
    char line[96]; snprintf(line, sizeof line, "%s", t);
    char extra[96] = "";
    if (h) { strncat(extra, h->name, sizeof(extra) - strlen(extra) - 1); }
    if (mk) { char mt[48]; maskText(mk, mt, sizeof mt); if (extra[0]) strncat(extra, " \x7f ", sizeof(extra) - strlen(extra) - 1); strncat(extra, mt, sizeof(extra) - strlen(extra) - 1); strncat(extra, " bins", sizeof(extra) - strlen(extra) - 1); }
    SchoolView sv = schoolView(d, ui.selDay);
    if (!extra[0]) snprintf(extra, sizeof extra, "%s", sv.inTerm ? "School day" : (sv.known ? "School holidays" : ""));
    if (sv.inTerm && weekday(ui.selDay) % 6 == 0 && !h && !mk) snprintf(extra, sizeof extra, "Weekend");
    if (portrait) { g.text(F18, in.x + 4, in.y + 20, line, TXT); g.textFit(F18, in.x + 4, in.y + 44, extra, MUTED, in.w - 8); }
    else { int w = g.text(F14, in.x, in.y + 13, line, TXT); g.textFit(F14, in.x + w + 10, in.y + 13, extra, MUTED, in.w - w - 10); }
  } else {
    int x = in.x + 4, yb = in.y + (portrait ? 22 : 13);
    g.fillCircle(x + 5, yb - 4, 5, HOL); x += 15; x += g.text(F14, x, yb, "Holiday", MUTED) + 14;
    g.fillRect(x, yb - 10, 14, 11, mix565(BG, SCHOOL, 90)); x += 19; x += g.text(F14, x, yb, "School hols", MUTED) + 14;
    for (int k = 0; k < BIN_COUNT; k++) if (k != BIN_GREEN || s.hasGreen) { g.fillCircle(x + 3, yb - 4, 3, LID[k]); x += 9; }
    x += 2; x += g.text(F14, x, yb, "Bins", MUTED) + 14;
    if (portrait) g.text(F14, in.x + 4, yb + 24, "Tap a day for details", DIM);
    else g.text(F14, in.x + in.w - 4, yb, "Tap a day", DIM, RIGHT);
  }
}

// ---------- upcoming ----------
static void drawUpcoming(Gfx &g, Data &d, const Settings &s, const Now &now) {
  bool portrait = g.H > g.W;
  g.text(C30, 14, 60, "Coming up", TXT);
  Event ev[14];
  int rowH = portrait ? 44 : 32, top = 70;
  int max = (g.H - 14 - top) / rowH;
  if (max > 14) max = 14;
  int n = upcoming(d, s, now, ev, max);
  if (!n) { g.text(F18, 14, 100, "Nothing yet - waiting for the first sync", MUTED); return; }
  for (int i = 0; i < n; i++) {
    const Event &e = ev[i];
    int y = top + i * rowH;
    if (i % 2 == 0) g.fillRound(8, y, g.W - 16, rowH - 2, 8, CARD);
    char t[32], in[24], txt[64];
    int yy, mm, dd; ymd(e.day, yy, mm, dd);
    snprintf(t, sizeof t, "%s %d %s", wdShort(weekday(e.day)), dd, monShort(mm));
    fmtIn(e.day - now.day, in, sizeof in);
    uint16_t inCol = e.day - now.day <= 1 ? ACCENT : MUTED;
    int x = portrait ? 16 : 104, base = y + (portrait ? 19 : 21), iy = y + (portrait ? 3 : 6);
    int tx;
    if (e.kind == EV_BIN) {
      int bx = x;
      for (int k = 0; k < BIN_COUNT; k++) if (e.mask & (1 << k)) { binIcon(g, (float)bx, (float)iy, 19, LID[k]); bx += 15; }
      maskText(e.mask, txt, sizeof txt);
      tx = bx + 8;
    } else {
      uint16_t c = e.kind == EV_HOL ? HOL : SCHOOL;
      int cy = iy + 9;
      if (e.kind == EV_HOL) g.fillCircle(x + 7.f, (float)cy, 6, (e.mask & HF_PART) ? mix565(CARD, HOL, 120) : HOL);
      else g.fillRound(x + 1, cy - 6, 12, 12, 3, c);
      snprintf(txt, sizeof txt, "%s", e.text);
      tx = x + 22;
    }
    if (portrait) {
      g.textFit(F18, tx, base, txt, TXT, g.W - tx - 18);
      g.text(F14, 18, y + 37, t, MUTED);
      g.text(F14, g.W - 18, y + 37, in, inCol, RIGHT);
    } else {
      g.text(F14, 18, base, t, MUTED);
      g.textFit(F18, tx, base, txt, TXT, g.W - tx - 100);
      g.text(F14, g.W - 18, base, in, inCol, RIGHT);
    }
  }
}

// ---------- device info ----------
static void drawQr(Gfx &g, const char *text, int x, int y, int size) {
  static char cached[80] = "";
  static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(8)], tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(8)];
  static bool ok = false;
  if (strcmp(cached, text)) {
    snprintf(cached, sizeof cached, "%s", text);
    ok = qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_MEDIUM, 1, 8, qrcodegen_Mask_AUTO, true);
  }
  g.fillRound(x, y, size, size, 8, RGB(255, 255, 255));
  if (!ok) return;
  int n = qrcodegen_getSize(qr);
  int sc = size / (n + 4);
  int off = (size - sc * n) / 2;
  for (int yy = 0; yy < n; yy++)
    for (int xx = 0; xx < n; xx++)
      if (qrcodegen_getModule(qr, xx, yy)) g.fillRect(x + off + xx * sc, y + off + yy * sc, sc, sc, RGB(0, 0, 0));
}

static void syncItem(Gfx &g, int &x, int y, const char *name, uint32_t t, const char *err) {
  uint16_t c = err[0] ? HOL : (t ? OKGREEN : DIM);
  g.fillCircle(x + 4.f, y - 4.f, 4, c); x += 12;
  x += g.text(F14, x, y, name, err[0] ? HOL : MUTED) + 14;
}

static void drawDevice(Gfx &g, const Data &d, const Settings &s, const UiStatus &st) {
  bool portrait = g.H > g.W;
  R qr, wf, sy;
  if (portrait) { qr = {10, 36, g.W - 20, 178}; wf = {10, 220, g.W - 20, 132}; sy = {10, 358, g.W - 20, 108}; }
  else { wf = {10, 36, 300, 128}; sy = {10, 170, 300, 86}; qr = {318, 36, g.W - 328, 220}; }
  char b[96], url[48];
  // QR: the settings page (or the setup hotspot)
  card(g, qr);
  bool online = st.wifi && st.ip[0];
  if (online) snprintf(url, sizeof url, "http://%s/", st.ip);
  else if (st.apOn) snprintf(url, sizeof url, "WIFI:S:%s;T:nopass;;", st.apName);
  else url[0] = 0;
  int qs = portrait ? 132 : 132;
  int qx = qr.x + (qr.w - qs) / 2, qy = qr.y + 12;
  if (url[0]) {
    drawQr(g, url, qx, qy, qs);
    if (portrait) g.text(F14, qr.x + qr.w / 2, qy + qs + 20, online ? "Scan for the settings page" : "Scan to join the hotspot", MUTED, CENTER);
    else {
      g.text(F14, qr.x + qr.w / 2, qy + qs + 22, online ? "Scan for the" : "Scan to join", MUTED, CENTER);
      g.text(F14, qr.x + qr.w / 2, qy + qs + 40, online ? "settings page" : "the hotspot", MUTED, CENTER);
    }
  } else {
    g.fillRound(qx, qy, qs, qs, 8, LINE);
    g.text(F18, qr.x + qr.w / 2, qy + qs / 2 + 6, "Offline", MUTED, CENTER);
  }
  // Wi-Fi
  card(g, wf);
  label(g, wf.x + 14, wf.y + 22, "WI-FI", ACCENT);
  if (st.wifi) {
    int n = wifiBars(st.rssi);
    barsIcon(g, wf.x + wf.w - 34, wf.y + 24, n, 2, n <= 1 ? AMBER : ACCENT);
    snprintf(b, sizeof b, "%s", st.ssid);
    g.textFit(F22, wf.x + 14, wf.y + 48, b, TXT, wf.w - 28);
    snprintf(b, sizeof b, "Signal %d dBm (%s)", st.rssi, signalWord(st.rssi));
    g.text(F14, wf.x + 14, wf.y + 68, b, MUTED);
    g.text(C30, wf.x + 14, wf.y + 100, st.ip, TXT);
    snprintf(b, sizeof b, "or http://%s.local", st.host[0] ? st.host : s.host);
    g.text(F14, wf.x + 14, wf.y + 119, b, MUTED);
  } else if (st.apOn) {
    g.text(F22, wf.x + 14, wf.y + 48, "Setup hotspot on", AMBER);
    snprintf(b, sizeof b, "Join \"%s\"", st.apName); g.textFit(F14, wf.x + 14, wf.y + 70, b, MUTED, wf.w - 28);
    g.text(C30, wf.x + 14, wf.y + 100, "192.168.4.1", TXT);
    if (st.ssid[0]) { snprintf(b, sizeof b, "Can't reach \"%s\"", st.ssid); g.textFit(F14, wf.x + 14, wf.y + 119, b, HOL, wf.w - 28); }
  } else {
    g.text(F22, wf.x + 14, wf.y + 48, "Not connected", HOL);
    snprintf(b, sizeof b, st.ssid[0] ? "Trying \"%s\"..." : "No Wi-Fi saved", st.ssid); g.textFit(F14, wf.x + 14, wf.y + 70, b, MUTED, wf.w - 28);
    g.text(F14, wf.x + 14, wf.y + 92, "A setup hotspot starts after 90 s", DIM);
  }
  // system
  card(g, sy);
  label(g, sy.x + 14, sy.y + 22, "SYSTEM", MUTED);
  uint32_t u = st.uptime;
  char up[24];
  if (u >= 86400) snprintf(up, sizeof up, "%lud %luh", (unsigned long)(u / 86400), (unsigned long)(u / 3600 % 24));
  else snprintf(up, sizeof up, "%luh %lum", (unsigned long)(u / 3600), (unsigned long)(u / 60 % 60));
  snprintf(b, sizeof b, "%s \x7f %s%s \x7f up %s", st.ver, st.resistive ? "Resistive" : "Capacitive", portrait ? "" : " touch", up);
  g.textFit(F14, sy.x + 14, sy.y + 42, b, TXT, sy.w - 28);
  snprintf(b, sizeof b, "MAC %s \x7f RAM %luK", st.mac, (unsigned long)st.heapKB);
  g.textFit(F14, sy.x + 14, sy.y + 61, b, MUTED, sy.w - 28);
  int x = sy.x + 14, yb = sy.y + 80;
  if (portrait) { g.text(F14, x, yb, "Synced:", MUTED); yb += 20; }
  syncItem(g, x, yb, "Bins", d.binSync, d.binErr);
  syncItem(g, x, yb, "Holidays", d.holSync, d.holErr);
  syncItem(g, x, yb, "School", d.termSync, d.termErr);
}

// ---------- on-screen settings ----------
enum { SI_STYLE, SI_ROT, SI_BRIGHT, SI_NIGHT, SI_CLOCK, SI_HOME, SI_TUNE, SI_VOLUME, SI_GREEN, SI_BINNIGHT, SI_BRINGIN, SI_UPDATE, SI_SYNC, SI_TOUCH, SI_REBOOT, SI_N };
static const char *SI_LABEL[SI_N] = {"Messages", "Screen", "Brightness", "Night dim", "Clock", "Back to clock", "Timer tune", "Volume", "Green bin",
                                     "Bin night from", "Bring-in reminder", "Firmware", "Sync now", "Touch", "Restart"};
static const char *TUNE_NAMES[] = {"Chime", "Westminster", "Ode to Joy", "Arcade", "Beeps"};
#define N_TUNES 5
static void siValue(int i, const Settings &s, const UiStatus &st, char *o, int n) {
  static const char *ROT[] = {"Landscape", "Portrait", "Landscape 180", "Portrait 180"};
  static const char *STY[] = {"Classic", "Funny", "Vulgar"};
  switch (i) {
    case SI_STYLE: snprintf(o, n, "%s", STY[s.style % 3]); break;
    case SI_ROT: snprintf(o, n, "%s", ROT[s.rotation & 3]); break;
    case SI_BRIGHT: snprintf(o, n, "%d%%", s.bright); break;
    case SI_NIGHT: if (s.nightBright) snprintf(o, n, "%d%%", s.nightBright); else snprintf(o, n, "Screen off"); break;
    case SI_CLOCK: snprintf(o, n, "%s", s.clock24 ? "24-hour" : "12-hour"); break;
    case SI_HOME:
      if (!s.homeAfter) snprintf(o, n, "Never");
      else if (s.homeAfter < 60) snprintf(o, n, "%d s", s.homeAfter);
      else snprintf(o, n, "%d min", s.homeAfter / 60);
      break;
    case SI_TUNE: snprintf(o, n, "%s", TUNE_NAMES[s.tune % N_TUNES]); break;
    case SI_VOLUME: if (s.volume) snprintf(o, n, "%d%%", s.volume); else snprintf(o, n, "Off"); break;
    case SI_GREEN: snprintf(o, n, "%s", s.hasGreen ? "Yes" : "No"); break;
    case SI_BINNIGHT: { int h = s.binNightMin / 60, m = s.binNightMin % 60; snprintf(o, n, "%d:%02d %s", (h + 11) % 12 + 1, m, h < 12 ? "am" : "pm"); break; }
    case SI_BRINGIN: snprintf(o, n, "%s", s.bringIn ? "On" : "Off"); break;
    case SI_UPDATE:
      if (st.updChecking) snprintf(o, n, "Checking...");
      else if (st.updAvail) snprintf(o, n, "Install %s", st.updVer);
      else snprintf(o, n, "%s \x7f Check", st.ver);
      break;
    case SI_SYNC: snprintf(o, n, "Tap"); break;
    case SI_TOUCH:
      if (st.resistive) snprintf(o, n, "Calibrate");
      else snprintf(o, n, "%s", s.touchMirrorX ? (s.touchMirrorY ? "Flip X+Y" : "Flip X") : (s.touchMirrorY ? "Flip Y" : "Normal"));
      break;
    default: snprintf(o, n, "Hold"); break;
  }
}
struct SetLayout { int cols, rowH, top, colW; };
static SetLayout setLayout(int W, int H) {
  if (H > W) return {1, 28, 36, W - 20};
  return {2, 28, 34, (W - 28) / 2};
}
static R siRect(const SetLayout &L, int i) {
  int perCol = (SI_N + L.cols - 1) / L.cols;
  int c = i / perCol, r = i % perCol;
  return {10 + c * (L.colW + 8), L.top + r * L.rowH, L.colW, L.rowH - 4};
}
static void drawSettings(Gfx &g, const Settings &s, const UiStatus &st) {
  SetLayout L = setLayout(g.W, g.H);
  char v[32];
  for (int i = 0; i < SI_N; i++) {
    R r = siRect(L, i);
    g.fillRound(r.x, r.y, r.w, r.h, 8, CARD);
    g.text(F18, r.x + 12, r.y + r.h / 2 + 6, SI_LABEL[i], TXT);
    siValue(i, s, st, v, sizeof v);
    uint16_t c = (i >= SI_SYNC) ? MUTED : (i == SI_STYLE && s.style == STYLE_VULGAR ? HOL : ACCENT);
    if (i == SI_UPDATE) c = st.updAvail ? AMBER : MUTED;
    g.text(F18, r.x + r.w - 12, r.y + r.h / 2 + 6, v, c, RIGHT);
  }
}

static int settingTap(int i, TouchEv ev, Settings &s, const UiStatus &st, Ui &ui) {
  char b[48];
  switch (i) {
    case SI_STYLE: s.style = (s.style + 1) % 3; break;
    case SI_ROT: s.rotation = (s.rotation + 1) & 3; break;
    case SI_BRIGHT: s.bright = s.bright >= 100 ? 20 : (s.bright / 20 + 1) * 20; break;
    case SI_NIGHT: { static const uint8_t v[] = {0, 5, 15, 30, 50}; int k = 0; while (k < 5 && v[k] != s.nightBright) k++; s.nightBright = v[(k + 1) % 5]; break; }
    case SI_CLOCK: s.clock24 = !s.clock24; break;
    case SI_HOME: {
      static const uint16_t v[] = {0, 15, 30, 60, 120, 300};
      int k = 0; while (k < 6 && v[k] != s.homeAfter) k++;
      s.homeAfter = v[(k + 1) % 6]; break;
    }
    case SI_TUNE: s.tune = (s.tune + 1) % N_TUNES; ui.showToast(TUNE_NAMES[s.tune], 1500); return UA_PREVIEW;
    case SI_VOLUME: s.volume = s.volume >= 100 ? 0 : (s.volume / 25 + 1) * 25; if (!s.volume) break; ui.showToast("Volume", 800); return UA_PREVIEW;
    case SI_GREEN: s.hasGreen = !s.hasGreen; break;
    case SI_BINNIGHT: s.binNightMin = s.binNightMin >= 21 * 60 ? 16 * 60 : (s.binNightMin / 60 + 1) * 60; break;
    case SI_BRINGIN: s.bringIn = !s.bringIn; break;
    case SI_UPDATE:
      if (st.updAvail) { if (ev == T_LONG) return UA_UPDATE; ui.showToast("Hold to install the update"); return UA_REDRAW; }
      ui.showToast("Checking GitHub for updates..."); return UA_UPDATE_CHECK;
    case SI_SYNC: ui.showToast("Syncing..."); return UA_SYNC;
    case SI_TOUCH:
      if (st.resistive) return UA_CAL;
      { int m = (s.touchMirrorX ? 1 : 0) | (s.touchMirrorY ? 2 : 0); m = (m + 1) & 3; s.touchMirrorX = m & 1; s.touchMirrorY = (m & 2) != 0; }
      ui.showToast("Touch flipped. Tap here again to undo");
      return UA_SETTINGS;
    case SI_REBOOT:
      if (ev == T_LONG) return UA_REBOOT;
      ui.showToast("Hold to restart"); return UA_REDRAW;
  }
  siValue(i, s, st, b, sizeof b);
  char t[64]; snprintf(t, sizeof t, "%s: %s", SI_LABEL[i], b);
  ui.showToast(t, 1500);
  return UA_SETTINGS;
}

// ---------- clock (main screen) ----------
static int chip(Gfx &g, int x, int y, const char *t, uint16_t dot, bool measure = false) {
  int w = g.textW(F18, t) + 36;
  if (measure) return w;
  g.fillRound(x, y, w, 32, 16, CARD);
  g.fillCircle(x + 15.f, y + 16.f, 5, dot);
  g.text(F18, x + 26, y + 22, t, TXT);
  return w;
}

// "6:32" + am/pm (+ seconds); centred on cx. Returns the width used.
static int bigTime(Gfx &g, const Now &now, const Settings &s, int cx, int base, const Font &f, bool secs, bool measure = false) {
  int h = now.min / 60, m = now.min % 60;
  char t[12], ap[4] = "", sc[4];
  if (s.clock24) snprintf(t, sizeof t, "%02d:%02d", h, m);
  else { snprintf(t, sizeof t, "%d:%02d", (h + 11) % 12 + 1, m); snprintf(ap, sizeof ap, "%s", h < 12 ? "am" : "pm"); }
  snprintf(sc, sizeof sc, "%02d", now.sec);
  const Font &sf = f.ascent > 80 ? C30 : F18;
  int sw = 0;
  if (ap[0]) sw = g.textW(sf, ap);
  if (secs && g.textW(sf, sc) > sw) sw = g.textW(sf, sc);
  int w = g.textW(f, t) + (sw ? sw + 8 : 0);
  if (measure) return w;
  int x = cx - w / 2;
  int tw = g.text(f, x, base, t, TXT);
  int capTop = base - (int)(f.ascent * 0.72f);
  if (ap[0]) g.text(sf, x + tw + 8, capTop + sf.ascent - 2, ap, MUTED);
  if (secs) g.text(sf, x + tw + 8, base, sc, DIM);
  return w;
}

static void dateLine(const Now &now, char *o, int n, bool shortForm) {
  int y, m, d; ymd(now.day, y, m, d);
  if (shortForm) snprintf(o, n, "%s %d %s", wdShort(weekday(now.day)), d, monShort(m));
  else snprintf(o, n, "%s %d %s", wdLong(weekday(now.day)), d, monLong(m));
}

struct Chip { char t[48]; uint16_t c; };
static int clockChips(Ui &ui, const Data &d, const Settings &s, const Now &now, const BinView &v, Chip *out) {
  int n = 0;
  if (ui.tm.active()) { char t[16]; fmtTimer(ui.tm.remaining(ui.ms), t, sizeof t); snprintf(out[n].t, 48, "Timer %s%s", t, ui.tm.paused ? " (paused)" : ""); out[n++].c = ACCENT; }
  if (v.st == BS_OUT) { snprintf(out[n].t, 48, "Bins are out"); out[n++].c = OKGREEN; }
  const Holiday *h = holidayOn(d, s, now.day);
  if (h) { snprintf(out[n].t, 48, "Today: %s", h->name); out[n++].c = HOL; }
  else {
    for (int i = 0; i < d.nHol && !h; i++) if (d.hol[i].day > now.day && holidayVisible(d.hol[i], s) && !(d.hol[i].flags & HF_PART)) h = &d.hol[i];
    if (h) { char in[24]; fmtIn(h->day - now.day, in, sizeof in); snprintf(out[n].t, 48, "%s %s", h->name, in); out[n++].c = HOL; }
  }
  SchoolView sv = schoolView(d, now.day);
  if (sv.known) {
    if (sv.inTerm) snprintf(out[n].t, 48, "Term %d \x7f Week %d", sv.term, sv.week);
    else { int y, m, dd; ymd(sv.nextStart, y, m, dd); snprintf(out[n].t, 48, "School hols \x7f back %d %s", dd, monShort(m)); }
    out[n++].c = SCHOOL;
  }
  return n;
}

struct ClockLayout { R bin; bool due; };
static ClockLayout clockLayout(int W, int H, bool due) {
  ClockLayout L; L.due = due;
  if (H > W) L.bin = {10, 146, W - 20, 248}; else L.bin = {200, 36, W - 210, 220};
  return L;
}

static void drawClockPage(Gfx &g, Ui &ui, Data &d, const Settings &s, const Now &now) {
  bool portrait = g.H > g.W;
  BinView v = binView(d, s, now);
  bool due = binDue(v);
  Chip ch[4]; int nc = clockChips(ui, d, s, now, v, ch);
  char b[48];
  if (!due) {
    const Font *f = &C120;
    if (bigTime(g, now, s, 0, 0, *f, true, true) > g.W - 16) f = &C72;
    if (portrait) {
      bigTime(g, now, s, g.W / 2, 200, *f, true);
      dateLine(now, b, sizeof b, false);
      g.text(F22, g.W / 2, 244, b, MUTED, CENTER);
      int y = 290;
      for (int i = 0; i < nc && y < g.H - 50; i++, y += 42) {
        int w = chip(g, 0, 0, ch[i].t, 0, true);
        if (w > g.W - 20) w = g.W - 20;
        chip(g, (g.W - w) / 2, y, ch[i].t, ch[i].c);
      }
    } else {
      bigTime(g, now, s, g.W / 2, 150, *f, true);
      dateLine(now, b, sizeof b, false);
      g.text(F22, g.W / 2, 190, b, MUTED, CENTER);
      // as many chips as fit on one row
      int total = 0, k = 0;
      for (; k < nc; k++) { int w = chip(g, 0, 0, ch[k].t, 0, true); if (total + w + (k ? 8 : 0) > g.W - 20) break; total += w + (k ? 8 : 0); }
      int x = (g.W - total) / 2;
      for (int i = 0; i < k; i++) x += chip(g, x, 212, ch[i].t, ch[i].c) + 8;
    }
    return;
  }
  // bins are due: smaller clock beside (or above) the reminder
  ClockLayout L = clockLayout(g.W, g.H, true);
  if (portrait) {
    bigTime(g, now, s, g.W / 2, 104, C72, false);
    dateLine(now, b, sizeof b, false);
    g.text(F18, g.W / 2, 132, b, MUTED, CENTER);
    drawBinPanel(g, L.bin, d, s, now, ui.ms);
    if (ui.tm.active()) { int w = chip(g, 0, 0, ch[0].t, 0, true); chip(g, (g.W - w) / 2, 410, ch[0].t, ch[0].c); }
  } else {
    int cx = L.bin.x / 2 + 2;
    bigTime(g, now, s, cx, 112, C72, false);
    int y, m, dd; ymd(now.day, y, m, dd);
    g.text(F22, cx, 148, wdLong(weekday(now.day)), MUTED, CENTER);
    snprintf(b, sizeof b, "%d %s", dd, monLong(m));
    g.text(F22, cx, 174, b, MUTED, CENTER);
    if (ui.tm.active()) { char t[16]; fmtTimer(ui.tm.remaining(ui.ms), t, sizeof t); timerIcon(g, cx - 34.f, 213.f, 8, ACCENT); g.text(C30, cx - 20, 224, t, TXT); }
    drawBinPanel(g, L.bin, d, s, now, ui.ms);
  }
}

// ---------- timer ----------
struct TimerLayout { int timeBase, statusBase; R preset[7]; R ctrl[5]; };  // ctrl: -1m, +1m, +10s, Reset, Start
static const int PRESET_SEC[7] = {60, 180, 300, 600, 900, 1800, 3600};
static const char *PRESET_LBL[7] = {"1m", "3m", "5m", "10m", "15m", "30m", "1h"};
static TimerLayout timerLayout(int W, int H) {
  TimerLayout L;
  if (H > W) {
    L.timeBase = 150; L.statusBase = 178;
    int pw = (W - 20 - 18) / 4;
    for (int i = 0; i < 7; i++) L.preset[i] = {10 + (i % 4) * (pw + 6), 196 + (i / 4) * 44, pw, 38};
    int cw = (W - 20 - 16) / 3;
    for (int i = 0; i < 3; i++) L.ctrl[i] = {10 + i * (cw + 8), 290, cw, 48};
    L.ctrl[3] = {10, 348, 96, 62};
    L.ctrl[4] = {114, 348, W - 124, 62};
  } else {
    L.timeBase = 124; L.statusBase = 147;
    int pw = (W - 20 - 36) / 7;
    for (int i = 0; i < 7; i++) L.preset[i] = {10 + i * (pw + 6), 156, pw, 32};
    for (int i = 0; i < 4; i++) L.ctrl[i] = {10 + i * 80, 196, 72, 52};
    L.ctrl[4] = {330, 196, W - 340, 52};
  }
  return L;
}
static void button(Gfx &g, const R &r, const char *t, uint16_t bg, uint16_t fg, const Font &f) {
  g.fillRound(r.x, r.y, r.w, r.h, 10, bg);
  g.text(f, r.x + r.w / 2, r.y + r.h / 2 + f.ascent / 2 - 3, t, fg, CENTER);
}

static void drawTimerPage(Gfx &g, Ui &ui, const Settings &s, const Now &now) {
  TimerLayout L = timerLayout(g.W, g.H);
  Timer &tm = ui.tm;
  char t[16], b[64];
  fmtTimer(tm.remaining(ui.ms), t, sizeof t);
  const Font *f = &C120;
  if (g.textW(*f, t) > g.W - 16) f = &C72;
  uint16_t col = tm.running ? TXT : (tm.paused ? AMBER : MUTED);
  g.text(*f, g.W / 2, L.timeBase, t, col, CENTER);
  if (tm.running) {
    uint32_t endIn = tm.remaining(ui.ms) / 1000;
    int em = now.min + (int)((now.sec + endIn) / 60);
    Now e = now; e.min = em % 1440;
    char et[16]; fmtTime(e, s, et, sizeof et);
    snprintf(b, sizeof b, "Running \x7f ends %s", et);
  } else if (tm.paused) snprintf(b, sizeof b, "Paused \x7f tap Resume");
  else snprintf(b, sizeof b, tm.setSec ? "Pick a time, then Start" : "Pick a time");
  g.text(F14, g.W / 2, L.statusBase, b, tm.running ? ACCENT : MUTED, CENTER);
  for (int i = 0; i < 7; i++) {
    bool sel = !tm.active() && tm.setSec == (uint32_t)PRESET_SEC[i];
    button(g, L.preset[i], PRESET_LBL[i], sel ? RGB(0, 80, 70) : CARD, sel ? ACCENT : TXT, F18);
  }
  button(g, L.ctrl[0], "-1 min", CARD, TXT, F18);
  button(g, L.ctrl[1], "+1 min", CARD, TXT, F18);
  button(g, L.ctrl[2], "+10 s", CARD, TXT, F18);
  button(g, L.ctrl[3], "Reset", CARD, tm.active() ? TXT : DIM, F18);
  const char *go = tm.running ? "Pause" : (tm.paused ? "Resume" : "Start");
  button(g, L.ctrl[4], go, tm.running ? AMBER : ACCENT, RGB(8, 24, 22), C30);
  if (g.H > g.W) {
    snprintf(b, sizeof b, "Tune: %s \x7f volume %d%%", TUNE_NAMES[s.tune % N_TUNES], s.volume);
    g.text(F14, g.W / 2, 440, b, DIM, CENTER);
  }
}

static int timerTouch(Ui &ui, TouchEv ev, int x, int y, int W, int H) {
  if (ev != T_TAP) return UA_NONE;
  TimerLayout L = timerLayout(W, H);
  Timer &tm = ui.tm;
  for (int i = 0; i < 7; i++) if (L.preset[i].hit(x, y)) {
    bool wasRunning = tm.running;
    tm.reset(); tm.setSec = PRESET_SEC[i];
    if (wasRunning) tm.start(ui.ms);
    return UA_TIMER;
  }
  if (L.ctrl[0].hit(x, y)) { tm.add(-60, ui.ms); return UA_TIMER; }
  if (L.ctrl[1].hit(x, y)) { tm.add(60, ui.ms); return UA_TIMER; }
  if (L.ctrl[2].hit(x, y)) { tm.add(10, ui.ms); return UA_TIMER; }
  if (L.ctrl[3].hit(x, y)) { tm.reset(); return UA_TIMER; }
  if (L.ctrl[4].hit(x, y)) {
    if (tm.running) tm.pause(ui.ms);
    else if (tm.remaining(ui.ms) == 0) { ui.showToast("Pick a time first"); return UA_REDRAW; }
    else tm.start(ui.ms);
    return UA_TIMER;
  }
  return UA_NONE;
}

// ---------- time's up ----------
struct AlarmLayout { R more, stop; };
static AlarmLayout alarmLayout(int W, int H) {
  AlarmLayout L;
  if (H > W) { L.stop = {20, H - 150, W - 40, 64}; L.more = {20, H - 78, W - 40, 52}; }
  else { L.more = {W / 2 - 180, H - 84, 160, 60}; L.stop = {W / 2 + 20, H - 84, 160, 60}; }
  return L;
}
static void drawAlarm(Gfx &g, Ui &ui, const Settings &s, const Now &now) {
  uint32_t t = ui.ms - ui.tm.ringSince;
  bool quiet = t > 300000;  // stops flashing after 5 minutes
  float pulse = quiet ? 1.f : 0.5f - 0.5f * cosf(t / 1000.f * 3.14159f);  // slow: one flash every 2 s
  uint16_t bg = mix565(RGB(30, 18, 0), AMBER, (uint8_t)(pulse * 255));
  uint16_t ink = pulse > 0.5f ? RGB(30, 20, 0) : TXT;
  g.clear(bg);
  int cy = g.H / 2 - (g.H > g.W ? 70 : 30);
  timerIcon(g, g.W / 2.f, cy - 74.f, 16, ink);
  const char *title = s.style ? quipGet(Q_TIMER_T, s.style, (ui.tm.ringSince / 1000) % quipCount(Q_TIMER_T, s.style)) : "TIME'S UP";
  bigText(g, g.W / 2, cy - 10, title, ink, g.W - 20);
  char b[48], l[16];
  fmtTimer(ui.tm.lastLen * 1000UL, l, sizeof l);
  snprintf(b, sizeof b, "%s timer finished", l);
  g.text(F22, g.W / 2, cy + 22, b, ink, CENTER);
  fmtTime(now, s, l, sizeof l);
  g.text(F18, g.W / 2, cy + 48, l, ink, CENTER);
  AlarmLayout L = alarmLayout(g.W, g.H);
  uint16_t btn = pulse > 0.5f ? RGB(30, 20, 0) : TXT, btnTxt = pulse > 0.5f ? AMBER : RGB(30, 20, 0);
  button(g, L.more, "+1 min", mix565(bg, btn, 60), ink, F22);
  button(g, L.stop, "Stop", btn, btnTxt, C30);
}

// ---------- update available ----------
struct UpdLayout { R box, go, skip; };
static UpdLayout updLayout(int W, int H) {
  UpdLayout L;
  int w = W > H ? 380 : W - 24, h = W > H ? 172 : 230;
  L.box = {(W - w) / 2, (H - h) / 2, w, h};
  if (W > H) { L.go = {L.box.x + 16, L.box.y + h - 62, (w - 44) / 2, 48}; L.skip = {L.go.x + L.go.w + 12, L.go.y, L.go.w, 48}; }
  else { L.go = {L.box.x + 16, L.box.y + h - 116, w - 32, 48}; L.skip = {L.go.x, L.go.y + 56, L.go.w, 46}; }
  return L;
}
static void drawUpdatePrompt(Gfx &g, const UiStatus &st) {
  g.fillRect(0, 0, g.W, g.H, RGB(0, 0, 0), 160);
  UpdLayout L = updLayout(g.W, g.H);
  g.fillRound(L.box.x, L.box.y, L.box.w, L.box.h, 14, CARD);
  g.strokeRound(L.box.x, L.box.y, L.box.w, L.box.h, 14, 2, ACCENT);
  g.text(C30, L.box.x + L.box.w / 2, L.box.y + 40, "Update available", TXT, CENTER);
  char b[64];
  int cx = L.box.x + L.box.w / 2;
  if (g.W > g.H) {
    snprintf(b, sizeof b, "DayPulse %s is ready (you have %s)", st.updVer, st.ver);
    g.textFit(F18, cx, L.box.y + 70, b, MUTED, L.box.w - 24, CENTER);
    g.text(F14, cx, L.box.y + 94, "Settings are kept. Tap outside for later.", DIM, CENTER);
  } else {
    snprintf(b, sizeof b, "DayPulse %s is ready", st.updVer); g.text(F18, cx, L.box.y + 68, b, MUTED, CENTER);
    snprintf(b, sizeof b, "You have %s. Settings are kept.", st.ver); g.textFit(F14, cx, L.box.y + 90, b, DIM, L.box.w - 20, CENTER);
  }
  button(g, L.go, "Update now", ACCENT, RGB(8, 24, 22), F22);
  button(g, L.skip, "Ignore this version", LINE, TXT, F18);
}

// ---------- frame ----------
void Ui::draw(Gfx &g, Data &d, const Settings &s, const Now &now, const UiStatus &st) {
  bool portrait = g.H > g.W;
  if (tm.ringing) { drawAlarm(g, *this, s, now); return; }
  g.clear(BG);
  header(g, *this, d, s, now, st, portrait, page != PG_CLOCK);
  if (page == PG_CLOCK) drawClockPage(g, *this, d, s, now);
  else if (page == PG_TIMER) drawTimerPage(g, *this, s, now);
  else if (page == PG_HOME) {
    HomeLayout L = homeLayout(g.W, g.H);
    drawBinPanel(g, L.bin, d, s, now, ms);
    drawHolidayCard(g, L.hol, d, s, now);
    drawSchoolCard(g, L.sch, d, now);
  } else if (page == PG_CAL) drawCalendar(g, *this, d, s, now);
  else if (page == PG_NEXT) drawUpcoming(g, d, s, now);
  else if (page == PG_INFO) drawDevice(g, d, s, st);
  else drawSettings(g, s, st);
  dots(g, page);
  if (st.updPrompt) drawUpdatePrompt(g, st);
  if (toast[0] && ms < toastUntil) {
    const Font &f = g.textW(F18, toast) + 36 > g.W - 16 ? F14 : F18;
    int w = g.textW(f, toast) + 36, h = 38;
    if (w > g.W - 8) w = g.W - 8;
    int x = (g.W - w) / 2, y = g.H - h - 18;
    g.fillRound(x, y, w, h, 19, RGB(48, 56, 70));
    g.textFit(f, g.W / 2, y + 25, toast, TXT, w - 16, CENTER);
  }
}

void Ui::showToast(const char *t, uint32_t dur) {
  strncpy(toast, t, sizeof(toast) - 1); toast[sizeof(toast) - 1] = 0;
  toastUntil = ms + dur;
}

static int binPanelTouch(Ui &ui, TouchEv ev, Data &d, const Settings &s, const Now &now) {
  const char *q;
  if (ev == T_TAP) {
    BinView before = binView(d, s, now);
    if (binTap(d, s, now)) {
      if (before.st == BS_BRINGIN) q = s.style ? quipRandom(Q_TOAST_IN, s.style) : "Bins are in";
      else if (before.st == BS_COUNTDOWN) q = s.style ? quipRandom(Q_TOAST_EARLY, s.style) : "Marked as out early";
      else q = s.style ? quipRandom(Q_TOAST_OUT, s.style) : "Bins are out";
      ui.showToast(q); return UA_SAVE_DATA;
    }
    if (before.st == BS_COUNTDOWN) { ui.showToast(s.style ? quipRandom(Q_TOAST_NOTYET, s.style) : "Not bin night yet"); return UA_REDRAW; }
    if (before.st == BS_OUT) { ui.showToast("Hold to undo"); return UA_REDRAW; }
  } else if (ev == T_LONG) {
    if (binUndo(d, s, now)) { ui.showToast(s.style ? quipRandom(Q_TOAST_UNDO, s.style) : "Undone"); return UA_SAVE_DATA; }
  }
  return UA_NONE;
}

int Ui::touch(TouchEv ev, int x, int y, Data &d, Settings &s, const Now &now, const UiStatus &st, int W, int H) {
  if (tm.ringing) {  // any tap stops it; "+1 min" restarts for a minute
    AlarmLayout L = alarmLayout(W, H);
    tm.ringing = false;
    if (L.more.hit(x, y)) { uint32_t keep = tm.setSec; tm.reset(); tm.setSec = 60; tm.start(ms); tm.setSec = keep; showToast("1 more minute"); }
    return UA_ALARM_STOP;
  }
  if (st.updPrompt) {
    UpdLayout L = updLayout(W, H);
    if (ev != T_TAP) return UA_NONE;
    if (L.go.hit(x, y)) return UA_UPDATE;
    if (L.skip.hit(x, y)) return UA_UPDATE_IGNORE;
    if (!L.box.hit(x, y)) return UA_UPDATE_LATER;
    return UA_NONE;
  }
  if (ev == T_SWIPE_L) { page = (page + 1) % PG_COUNT; return UA_PAGE; }
  if (ev == T_SWIPE_R) { page = (page + PG_COUNT - 1) % PG_COUNT; return UA_PAGE; }
  if (page == PG_CAL && (ev == T_SWIPE_U || ev == T_SWIPE_D)) { calOffset += ev == T_SWIPE_U ? 1 : -1; selDay = 0; return UA_REDRAW; }
  if (y > H - 22 && ev == T_TAP && x > W / 2 - 50 && x < W / 2 + 50) { page = (page + 1) % PG_COUNT; return UA_PAGE; }  // page dots
  if (y < 30 && ev == T_TAP) {  // header: pills, or the Wi-Fi status
    if (x >= binPillX0 && x < binPillX1) { page = PG_CLOCK; return UA_PAGE; }
    if (x >= tmPillX0 && x < tmPillX1) { page = PG_TIMER; return UA_PAGE; }
    if (x > W / 2) { page = page == PG_INFO ? PG_CLOCK : PG_INFO; return UA_PAGE; }
  }
  if (page == PG_TIMER) return timerTouch(*this, ev, x, y, W, H);
  if (page == PG_CLOCK) {
    ClockLayout L = clockLayout(W, H, true);
    if (binDue(binView(d, s, now)) && L.bin.hit(x, y)) return binPanelTouch(*this, ev, d, s, now);
    if (ev == T_TAP) { page = PG_TIMER; return UA_PAGE; }  // tap the clock for the timer
    return UA_NONE;
  }
  if (page == PG_SET) {
    SetLayout L = setLayout(W, H);
    for (int i = 0; i < SI_N; i++) if (siRect(L, i).hit(x, y) && (ev == T_TAP || ev == T_LONG)) return settingTap(i, ev, s, st, *this);
    return UA_NONE;
  }
  if (page == PG_HOME) {
    HomeLayout L = homeLayout(W, H);
    if (L.bin.hit(x, y)) return binPanelTouch(*this, ev, d, s, now);
    if (ev == T_TAP && (L.hol.hit(x, y) || L.sch.hit(x, y))) { page = L.hol.hit(x, y) ? PG_NEXT : PG_CAL; return UA_PAGE; }
    return UA_NONE;
  }
  if (page == PG_CAL && ev == T_TAP) {
    CalLayout L = calLayout(W, H);
    if (L.prev.hit(x, y)) { calOffset--; selDay = 0; return UA_REDRAW; }
    if (L.next.hit(x, y)) { calOffset++; selDay = 0; return UA_REDRAW; }
    if (calOffset && L.title.hit(x, y) && x < L.prev.x) { calOffset = 0; selDay = 0; return UA_REDRAW; }
    if (L.grid.hit(x, y)) {
      int yy, mm; monthOf(now, calOffset, yy, mm);
      int32_t first = dayNum(yy, mm, 1);
      int lead = (weekday(first) + 6) % 7, nd = daysInMonth(yy, mm);
      int rows = (lead + nd + 6) / 7, rh = L.grid.h / rows;
      int c = (int)((x - L.grid.x) * 7 / L.grid.w), r = (y - L.grid.y) / rh;
      if (r >= rows) return UA_NONE;
      selDay = first - lead + r * 7 + c; selUntil = ms + 8000;
      return UA_REDRAW;
    }
  }
  return UA_NONE;
}

// ---------- special screens ----------
void Ui::drawMessage(Gfx &g, const char *title, const char *l1, const char *l2, int progress) {
  g.clear(BG);
  int cx = g.W / 2, cy = g.H / 2;
  g.text(C44, cx, cy - 16, title, TXT, CENTER);
  if (l1) g.text(F18, cx, cy + 18, l1, MUTED, CENTER);
  if (l2) g.text(F18, cx, cy + 44, l2, MUTED, CENTER);
  if (progress >= 0) {
    int w = g.W - 80;
    g.fillRound(40, cy + 64, w, 10, 5, LINE);
    g.fillRound(40, cy + 64, w * progress / 100, 10, 5, ACCENT);
  }
}

void Ui::drawSetup(Gfx &g, const UiStatus &st) {
  g.clear(BG);
  bool portrait = g.H > g.W;
  int x = portrait ? 18 : 24;
  binIcon(g, (float)(g.W - (portrait ? 70 : 90)), portrait ? 24.f : 30.f, portrait ? 52.f : 70.f, LID[BIN_RECYCLE]);
  g.text(C44, x, portrait ? 66 : 64, "DayPulse", TXT);
  g.text(F18, x, portrait ? 92 : 92, "Let's get you on Wi-Fi", ACCENT);
  int y = portrait ? 140 : 132;
  char b[64];
  const char *steps[3];
  snprintf(b, sizeof b, "Join Wi-Fi \"%s\"", st.apName);
  steps[0] = b;
  steps[1] = "Open 192.168.4.1 if needed";
  steps[2] = "Pick Wi-Fi + enter your address";
  for (int i = 0; i < 3; i++) {
    g.fillCircle(x + 12.f, y - 6.f, 12, CARD);
    char n[2] = {(char)('1' + i), 0};
    g.text(F18, x + 12, y, n, ACCENT, CENTER);
    g.textFit(portrait ? F14 : F18, x + 34, y - (portrait ? 1 : 0), steps[i], TXT, g.W - x - 40);
    y += portrait ? 44 : 36;
  }
  if (portrait) {
    g.text(F14, x, g.H - 40, "Or send Wi-Fi from the DayPulse", MUTED);
    g.text(F14, x, g.H - 20, "flasher over USB (Chrome or Edge).", MUTED);
  } else g.text(F14, x, g.H - 18, "Or send Wi-Fi from the DayPulse flasher over USB (Chrome or Edge).", MUTED);
}

void Ui::drawCalib(Gfx &g, int step, int tx, int ty) {
  g.clear(BG);
  g.text(C30, g.W / 2, g.H / 2 - 10, "Touch calibration", TXT, CENTER);
  char b[48]; snprintf(b, sizeof b, "Tap the centre of the cross (%d of 3)", step + 1);
  g.text(F18, g.W / 2, g.H / 2 + 20, b, MUTED, CENTER);
  g.line((float)tx - 14, (float)ty, (float)tx + 14, (float)ty, 2, ACCENT);
  g.line((float)tx, (float)ty - 14, (float)tx, (float)ty + 14, 2, ACCENT);
  g.ring((float)tx, (float)ty, 8, 1.5f, TXT);
}
