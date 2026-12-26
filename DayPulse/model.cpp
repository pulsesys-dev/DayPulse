#include "model.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>

// ---------------- dates ----------------
int32_t dayNum(int y, int m, int d) {  // Howard Hinnant's days_from_civil
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int32_t)doe - 719468;
}
void ymd(int32_t z, int &y, int &m, int &d) {
  z += 719468;
  int era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = (int)yoe + era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y += m <= 2;
}
int weekday(int32_t dn) { int w = (int)((dn + 4) % 7); return w < 0 ? w + 7 : w; }
static const char *WD[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *WDL[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const char *MS[] = {"", "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static const char *ML[] = {"", "January", "February", "March", "April", "May", "June", "July", "August",
                           "September", "October", "November", "December"};
const char *wdShort(int w) { return WD[w % 7]; }
const char *wdLong(int w) { return WDL[w % 7]; }
const char *monShort(int m) { return (m >= 1 && m <= 12) ? MS[m] : ""; }
const char *monLong(int m) { return (m >= 1 && m <= 12) ? ML[m] : ""; }
static bool prefixCI(const char *s, const char *p, int n) {
  for (int i = 0; i < n; i++) if (tolower((unsigned char)s[i]) != tolower((unsigned char)p[i])) return false;
  return true;
}
int monthFromName(const char *s) {
  for (int m = 1; m <= 12; m++) if (prefixCI(s, ML[m], 3)) return m;
  return 0;
}
int weekdayFromName(const char *s) {
  for (int w = 0; w < 7; w++) if (prefixCI(s, WDL[w], 3)) return w;
  return -1;
}
int daysInMonth(int y, int m) { return dayNum(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - dayNum(y, m, 1); }
void fmtDay(int32_t dn, char *out, int n, bool lw) {
  int y, m, d; ymd(dn, y, m, d);
  snprintf(out, n, "%s %d %s", lw ? wdLong(weekday(dn)) : wdShort(weekday(dn)), d, monShort(m));
}

// ---------------- data ----------------
void Data::addHoliday(int32_t day, const char *name, uint8_t flags) {
  for (int i = 0; i < nHol; i++) if (hol[i].day == day && !strcmp(hol[i].name, name)) return;
  if (nHol >= MAX_HOL) return;
  Holiday &h = hol[nHol++];
  h.day = day; h.flags = flags;
  strncpy(h.name, name, sizeof(h.name) - 1); h.name[sizeof(h.name) - 1] = 0;
}
void Data::sortHolidays() {
  for (int i = 1; i < nHol; i++) { Holiday t = hol[i]; int j = i - 1; while (j >= 0 && hol[j].day > t.day) { hol[j + 1] = hol[j]; j--; } hol[j + 1] = t; }
}
void Data::addTerm(int year, int n, int32_t s, int32_t e) {
  for (int i = 0; i < nTerm; i++) if (term[i].year == year && term[i].n == n) { term[i].start = s; term[i].end = e; return; }
  if (nTerm >= MAX_TERMS) return;
  term[nTerm++] = {(int16_t)year, (uint8_t)n, s, e};
}
void Data::sortTerms() {
  for (int i = 1; i < nTerm; i++) { Term t = term[i]; int j = i - 1; while (j >= 0 && term[j].start > t.start) { term[j + 1] = term[j]; j--; } term[j + 1] = t; }
}

// Fallback copies of the official pages (checked 17 Nov 2026). Replaced on the first successful sync.
void Data::loadBuiltIn() {
  struct H { int y, m, d; const char *n; uint8_t f; };
  static const H hs[] = {
    {2026,1,1,"New Year's Day",0},{2026,1,26,"Australia Day",0},{2026,4,3,"Good Friday",0},
    {2026,4,4,"The day after Good Friday",0},{2026,4,5,"Easter Sunday",0},{2026,4,6,"Easter Monday",0},
    {2026,4,25,"Anzac Day",0},{2026,5,4,"Labour Day",0},{2026,8,12,"Ekka (Brisbane only)",HF_EKKA},
    {2026,10,5,"King's Birthday",0},{2026,12,24,"Christmas Eve (from 6pm)",HF_PART},{2026,12,25,"Christmas Day",0},
    {2026,12,26,"Boxing Day",0},{2026,12,28,"Boxing Day (extra day)",HF_EXTRA},
    {2027,1,1,"New Year's Day",0},{2027,1,26,"Australia Day",0},{2027,3,26,"Good Friday",0},
    {2027,3,27,"The day after Good Friday",0},{2027,3,28,"Easter Sunday",0},{2027,3,29,"Easter Monday",0},
    {2027,4,26,"Anzac Day",0},{2027,5,3,"Labour Day",0},{2027,8,11,"Ekka (Brisbane only)",HF_EKKA},
    {2027,10,4,"King's Birthday",0},{2027,12,24,"Christmas Eve (from 6pm)",HF_PART},{2027,12,25,"Christmas Day",0},
    {2027,12,27,"Christmas Day (extra day)",HF_EXTRA},{2027,12,26,"Boxing Day",0},{2027,12,28,"Boxing Day (extra day)",HF_EXTRA},
    {2028,1,1,"New Year's Day",0},{2028,1,3,"New Year's Day (extra day)",HF_EXTRA},{2028,1,26,"Australia Day",0},
    {2028,4,14,"Good Friday",0},{2028,4,15,"The day after Good Friday",0},{2028,4,16,"Easter Sunday",0},
    {2028,4,17,"Easter Monday",0},{2028,4,25,"Anzac Day",0},{2028,5,1,"Labour Day",0},
    {2028,8,16,"Ekka (Brisbane only)",HF_EKKA},{2028,10,2,"King's Birthday",0},{2028,12,24,"Christmas Eve (from 6pm)",HF_PART},
    {2028,12,25,"Christmas Day",0},{2028,12,26,"Boxing Day",0},
    {2029,1,1,"New Year's Day",0},{2029,1,26,"Australia Day",0},{2029,3,30,"Good Friday",0},
    {2029,3,31,"The day after Good Friday",0},{2029,4,1,"Easter Sunday",0},{2029,4,2,"Easter Monday",0},
    {2029,4,25,"Anzac Day",0},{2029,5,7,"Labour Day",0},{2029,8,15,"Ekka (Brisbane only)",HF_EKKA},
    {2029,10,1,"King's Birthday",0},{2029,12,24,"Christmas Eve (from 6pm)",HF_PART},{2029,12,25,"Christmas Day",0},
    {2029,12,26,"Boxing Day",0},
  };
  nHol = 0;
  for (auto &h : hs) addHoliday(dayNum(h.y, h.m, h.d), h.n, h.f);
  sortHolidays();
  struct T { int y, n, sm, sd, em, ed; };
  static const T ts[] = {
    {2026,1,1,27,4,2},{2026,2,4,20,6,26},{2026,3,7,13,9,18},{2026,4,10,6,12,11},
    {2027,1,1,27,3,25},{2027,2,4,12,6,25},{2027,3,7,12,9,17},{2027,4,10,5,12,10},
    {2028,1,1,24,3,31},{2028,2,4,18,6,23},{2028,3,7,10,9,15},{2028,4,10,3,12,8},
    {2029,1,1,22,3,29},{2029,2,4,16,6,22},{2029,3,7,9,9,14},{2029,4,10,2,12,7},
  };
  nTerm = 0;
  for (auto &t : ts) addTerm(t.y, t.n, dayNum(t.y, t.sm, t.sd), dayNum(t.y, t.em, t.ed));
  sortTerms();
}

// Gold Coast's show holiday isn't in the state table. Built-in copy for when the show page can't be read.
void addBuiltInShow(Data &d, const char *region) {
  bool gc = false;
  for (const char *p = region; *p; p++) if (prefixCI(p, "gold coast", 10)) gc = true;
  if (!gc) return;
  d.addHoliday(dayNum(2026, 8, 28), "Gold Coast Show", HF_SHOW);
  d.addHoliday(dayNum(2027, 8, 27), "Gold Coast Show", HF_SHOW);
  d.sortHolidays();
}

// ---------------- bins ----------------
static inline bool binOn(const Settings &s, int i) { return i != BIN_GREEN || s.hasGreen; }
static int32_t earliest(const Data &d, const Now &now) { return d.doneDay >= now.day ? d.doneDay + 1 : now.day; }

void binRoll(Data &d, const Settings &s, const Now &now) {
  int32_t e = earliest(d, now);
  for (int i = 0; i < BIN_COUNT; i++) {
    BinSvc &b = d.bin[i];
    if (!b.next || !b.period) continue;
    if (b.next < e) b.next += ((e - b.next + b.period - 1) / b.period) * b.period;
  }
}

uint8_t binMaskOn(const Data &d, const Settings &s, int32_t day) {
  uint8_t m = 0;
  for (int i = 0; i < BIN_COUNT; i++) {
    const BinSvc &b = d.bin[i];
    if (!binOn(s, i) || !b.next || !b.period) continue;
    int32_t diff = day - b.next;
    if (((diff % b.period) + b.period) % b.period == 0) m |= 1 << i;
  }
  return m;
}

static int32_t firstAfter(const Data &d, const Settings &s, int32_t after) {
  int32_t best = 0;
  for (int i = 0; i < BIN_COUNT; i++) {
    const BinSvc &b = d.bin[i];
    if (!binOn(s, i) || !b.next || !b.period) continue;
    int32_t n = b.next;
    if (n <= after) n += ((after - n) / b.period + 1) * b.period;
    if (!best || n < best) best = n;
  }
  return best;
}

BinView binView(Data &d, const Settings &s, const Now &now) {
  BinView v;
  for (int pass = 0; pass < 2; pass++) {
    binRoll(d, s, now);
    int32_t c = firstAfter(d, s, earliest(d, now) - 1);
    if (d.outDay > d.doneDay && d.outDay >= now.day && (!c || d.outDay < c)) c = d.outDay;
    if (!c) return v;
    v.day = c;
    v.mask = binMaskOn(d, s, c);
    v.nextDay = firstAfter(d, s, c);
    v.nextMask = v.nextDay ? binMaskOn(d, s, v.nextDay) : 0;
    long nowAbs = (long)now.day * 1440 + now.min;
    long night = (long)(c - 1) * 1440 + s.binNightMin;
    long bring = (long)c * 1440 + s.bringInMin;
    bool out = d.outDay == c;
    if (nowAbs < night && !out) { v.st = BS_COUNTDOWN; v.secsLeft = (night - nowAbs) * 60 - now.sec; return v; }
    if (nowAbs < bring) { v.st = out ? BS_OUT : BS_NIGHT; return v; }
    if (s.bringIn && out) { v.st = BS_BRINGIN; return v; }
    d.doneDay = c;  // collection's over: move on to the next one
  }
  return v;
}

bool binTap(Data &d, const Settings &s, const Now &now) {
  BinView v = binView(d, s, now);
  if (v.st == BS_NIGHT || (v.st == BS_COUNTDOWN && v.day - now.day <= 1)) { d.outDay = v.day; return true; }
  if (v.st == BS_BRINGIN) { d.doneDay = v.day; return true; }
  return false;
}

bool binUndo(Data &d, const Settings &s, const Now &now) {
  BinView v = binView(d, s, now);
  if (v.st == BS_OUT) { d.outDay = 0; return true; }
  if (d.doneDay && d.doneDay == d.outDay && d.doneDay >= now.day) { d.doneDay = 0; return true; }
  return false;
}

void manualToBins(Data &d, const Settings &s, int32_t today) {
  int32_t g = today + ((s.manualWd - weekday(today)) + 7) % 7;
  d.bin[BIN_GENERAL] = {g, 7};
  d.bin[BIN_RECYCLE] = {s.manualRecycle, 14};
  int32_t gr = s.manualGreen ? s.manualGreen : (s.manualRecycle ? s.manualRecycle + 7 : 0);
  d.bin[BIN_GREEN] = {gr, 14};
}

// ---------------- holidays ----------------
bool holidayVisible(const Holiday &h, const Settings &s) {
  if (h.flags & HF_EKKA) return s.ekka;
  if (h.flags & HF_PART) return s.partDays;
  return true;
}
const Holiday *holidayOn(const Data &d, const Settings &s, int32_t day) {
  for (int i = 0; i < d.nHol; i++) if (d.hol[i].day == day && holidayVisible(d.hol[i], s) && !(d.hol[i].flags & HF_PART)) return &d.hol[i];
  for (int i = 0; i < d.nHol; i++) if (d.hol[i].day == day && holidayVisible(d.hol[i], s)) return &d.hol[i];
  return nullptr;
}
const Holiday *nextHoliday(const Data &d, const Settings &s, int32_t from) {
  for (int i = 0; i < d.nHol; i++) if (d.hol[i].day >= from && holidayVisible(d.hol[i], s)) return &d.hol[i];
  return nullptr;
}

// ---------------- school ----------------
static int32_t mondayOf(int32_t dn) { return dn - (weekday(dn) + 6) % 7; }

SchoolView schoolView(const Data &d, int32_t today) {
  SchoolView v;
  for (int i = 0; i < d.nTerm; i++) {
    const Term &t = d.term[i];
    if (today >= t.start && today <= t.end) {
      v.known = v.inTerm = true; v.term = t.n; v.end = t.end;
      v.week = (int)((today - mondayOf(t.start)) / 7) + 1;
      v.weeks = (int)((mondayOf(t.end) - mondayOf(t.start)) / 7) + 1;
      return v;
    }
    if (t.start > today) {
      v.known = true; v.nextStart = t.start; v.nextTerm = t.n;
      v.holStart = i > 0 ? d.term[i - 1].end + 1 : 0;
      return v;
    }
  }
  return v;
}
bool isSchoolHoliday(const Data &d, int32_t day) {
  for (int i = 0; i + 1 < d.nTerm; i++)
    if (day > d.term[i].end && day < d.term[i + 1].start) return true;
  return false;
}

// ---------------- upcoming ----------------
static void push(Event *out, int &n, int max, int32_t day, uint8_t kind, uint8_t mask, const char *txt) {
  if (n >= max) {  // replace the latest one if this is sooner
    int last = 0;
    for (int i = 1; i < n; i++) if (out[i].day > out[last].day) last = i;
    if (out[last].day <= day) return;
    n--; out[last] = out[n];
  }
  Event &e = out[n++];
  e.day = day; e.kind = kind; e.mask = mask;
  strncpy(e.text, txt, sizeof(e.text) - 1); e.text[sizeof(e.text) - 1] = 0;
}

int upcoming(const Data &d, const Settings &s, const Now &now, Event *out, int max) {
  int n = 0;
  int32_t horizon = now.day + 366;
  BinView bv = binView(const_cast<Data &>(d), s, now);
  int32_t c = bv.day;
  for (int k = 0; k < 3 && c; k++) {
    push(out, n, max, c, EV_BIN, binMaskOn(d, s, c), "");
    c = firstAfter(d, s, c);
  }
  int nh = 0;
  for (int i = 0; i < d.nHol && nh < 10; i++) {
    const Holiday &h = d.hol[i];
    if (h.day < now.day || h.day > horizon || !holidayVisible(h, s)) continue;
    push(out, n, max, h.day, EV_HOL, h.flags, h.name); nh++;
  }
  char t[48];
  for (int i = 0; i < d.nTerm; i++) {
    const Term &tm = d.term[i];
    if (tm.start >= now.day && tm.start <= horizon) { snprintf(t, sizeof t, "Term %d starts", tm.n); push(out, n, max, tm.start, EV_TERM_START, tm.n, t); }
    if (tm.end >= now.day && tm.end <= horizon) { snprintf(t, sizeof t, "Last day of Term %d", tm.n); push(out, n, max, tm.end, EV_TERM_END, tm.n, t); }
  }
  for (int i = 1; i < n; i++) {
    Event e = out[i]; int j = i - 1;
    while (j >= 0 && (out[j].day > e.day || (out[j].day == e.day && out[j].kind > e.kind))) { out[j + 1] = out[j]; j--; }
    out[j + 1] = e;
  }
  return n;
}
