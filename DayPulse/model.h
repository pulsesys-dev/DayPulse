// DayPulse - data model: dates, bins, public holidays, school terms.
// Portable (no Arduino dependencies) so it can be unit-tested on a PC.
#pragma once
#include <stdint.h>

// ---------- dates (day numbers = days since 1970-01-01) ----------
int32_t dayNum(int y, int m, int d);
void ymd(int32_t dn, int &y, int &m, int &d);
int weekday(int32_t dn);  // 0=Sun .. 6=Sat
const char *wdShort(int wd);
const char *wdLong(int wd);
const char *monShort(int m);
const char *monLong(int m);
int monthFromName(const char *s);    // "jan", "January" -> 1, 0 if none
int weekdayFromName(const char *s);  // "Tue", "Tuesday" -> 2, -1 if none
int daysInMonth(int y, int m);
// "Tue 17 Nov"
void fmtDay(int32_t dn, char *out, int n, bool longWd = false);

struct Now { int32_t day; int min; int sec; };  // local date + minute of day

// ---------- settings ----------
enum { BIN_GENERAL, BIN_RECYCLE, BIN_GREEN, BIN_COUNT };
enum { SRC_GOLDCOAST = 0, SRC_MANUAL = 1 };

struct Settings {
  // bins
  uint8_t binSrc = SRC_GOLDCOAST;
  char addr[96] = "";
  char geoId[48] = "";
  char matched[96] = "";
  bool hasGreen = true;
  uint8_t manualWd = 2;            // collection weekday (manual mode)
  int32_t manualRecycle = 0;       // a recycling collection date (manual mode)
  int32_t manualGreen = 0;         // a green collection date (manual mode), 0 = alternate weeks
  uint16_t binNightMin = 18 * 60;  // when bin night starts (on the eve)
  bool bringIn = true;
  uint16_t bringInMin = 12 * 60;   // collection day: bring-in reminder from
  // holidays
  char showRegion[32] = "Gold Coast";
  bool ekka = false;               // Brisbane Royal Queensland Show day
  bool partDays = true;            // Christmas Eve 6pm-midnight
  // display
  uint8_t rotation = 0;            // 0 landscape, 1 portrait, 2 landscape flipped, 3 portrait flipped
  uint8_t bright = 80;             // %
  uint8_t nightBright = 15;        // %
  uint8_t nightFrom = 22, nightTo = 6;
  uint16_t homeAfter = 60;         // seconds before going back to the clock (0 = never)
  bool invert = false;
  bool touchMirrorX = false, touchMirrorY = false;
  bool clock24 = false;
  uint8_t style = 1;               // bin messages: 0 Classic, 1 Funny, 2 Vulgar
  uint8_t tune = 0;                // timer tune (audio.h)
  uint8_t volume = 70;             // speaker %, 0 = silent
  bool binChime = true;            // play a chime when bin night starts
  bool updCheck = true;            // look for new firmware on GitHub (start-up + daily)
  char ignoreVer[16] = "";         // a release the user chose to skip
  char host[24] = "daypulse";
  char tz[40] = "AEST-10";
};

// ---------- data ----------
enum { HF_PART = 1, HF_SHOW = 2, HF_EXTRA = 4, HF_EKKA = 8 };
struct Holiday { int32_t day; uint8_t flags; char name[40]; };
struct Term { int16_t year; uint8_t n; int32_t start, end; };

#define MAX_HOL 96
#define MAX_TERMS 32

struct BinSvc { int32_t next; uint8_t period; };

struct Data {
  BinSvc bin[BIN_COUNT] = {{0, 7}, {0, 14}, {0, 14}};
  Holiday hol[MAX_HOL];
  int nHol = 0;
  Term term[MAX_TERMS];
  int nTerm = 0;
  // sync bookkeeping (unix seconds, 0 = never)
  uint32_t binSync = 0, holSync = 0, termSync = 0;
  char binErr[48] = "", holErr[48] = "", termErr[48] = "";
  // bin interaction
  int32_t outDay = 0;   // collection day the bins were put out for
  int32_t doneDay = 0;  // last collection day that's finished (bins in)

  void addHoliday(int32_t day, const char *name, uint8_t flags);
  void sortHolidays();
  void addTerm(int year, int n, int32_t s, int32_t e);
  void sortTerms();
  void loadBuiltIn();  // fallback data, used until the first sync
};

// ---------- derived state ----------
enum BinState { BS_NONE, BS_COUNTDOWN, BS_NIGHT, BS_OUT, BS_BRINGIN };
struct BinView {
  BinState st = BS_NONE;
  int32_t day = 0;     // collection day
  uint8_t mask = 0;    // bins collected that day
  long secsLeft = 0;   // countdown to bin night
  int32_t nextDay = 0; uint8_t nextMask = 0;  // the collection after
};

struct SchoolView {
  bool known = false, inTerm = false;
  int term = 0, week = 0, weeks = 0;
  int32_t end = 0;        // in term: last day of term
  int32_t nextStart = 0;  // holidays: first day back
  int nextTerm = 0;
  int32_t holStart = 0;   // holidays: first day of the break
};

void binRoll(Data &d, const Settings &s, const Now &now);
BinView binView(Data &d, const Settings &s, const Now &now);
// tap on the bin panel. Returns true if something changed.
bool binTap(Data &d, const Settings &s, const Now &now);
bool binUndo(Data &d, const Settings &s, const Now &now);
uint8_t binMaskOn(const Data &d, const Settings &s, int32_t day);

const Holiday *holidayOn(const Data &d, const Settings &s, int32_t day);
const Holiday *nextHoliday(const Data &d, const Settings &s, int32_t from);
bool holidayVisible(const Holiday &h, const Settings &s);
SchoolView schoolView(const Data &d, int32_t today);
bool isSchoolHoliday(const Data &d, int32_t day);  // false when unknown

struct Event { int32_t day; uint8_t kind; uint8_t mask; char text[48]; };
enum { EV_BIN, EV_HOL, EV_TERM_START, EV_TERM_END };
int upcoming(const Data &d, const Settings &s, const Now &now, Event *out, int max);

void manualToBins(Data &d, const Settings &s, int32_t today);
void addBuiltInShow(Data &d, const char *region);
