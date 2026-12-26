// DayPulse - screens. Portable: draws into a Gfx framebuffer, takes touch events.
#pragma once
#include "gfx.h"
#include "model.h"

enum Page { PG_CLOCK, PG_HOME, PG_CAL, PG_NEXT, PG_TIMER, PG_INFO, PG_SET, PG_COUNT };
// what a touch asks the main loop to do
enum UiAct { UA_NONE, UA_REDRAW, UA_SAVE_DATA, UA_PAGE, UA_SETTINGS, UA_SYNC, UA_CAL, UA_REBOOT,
             UA_TIMER,       // timer started/changed
             UA_ALARM_STOP,  // time's-up dismissed
             UA_PREVIEW,     // play the chosen tune once
             UA_UPDATE,      // install the GitHub update
             UA_UPDATE_IGNORE, UA_UPDATE_LATER, UA_UPDATE_CHECK };

// Countdown timer. All times are millis().
struct Timer {
  uint32_t setSec = 300;      // the length picked
  bool running = false, paused = false;
  uint32_t endMs = 0;         // while running
  uint32_t leftMs = 0;        // while paused
  bool ringing = false;       // time's up
  uint32_t ringSince = 0;
  uint32_t lastLen = 300;     // length of the run that just finished
  bool active() const { return running || paused; }
  uint32_t remaining(uint32_t now) const {
    if (running) return endMs > now ? endMs - now : 0;
    return paused ? leftMs : setSec * 1000UL;
  }
  void start(uint32_t now) {
    uint32_t l = paused ? leftMs : setSec * 1000UL;
    if (!l) return;
    lastLen = paused ? lastLen : setSec;
    endMs = now + l; running = true; paused = false;
  }
  void pause(uint32_t now) { leftMs = remaining(now); running = false; paused = true; }
  void reset() { running = paused = false; }
  void add(long sec, uint32_t now) {  // adjust whatever is showing
    if (running) { long r = (long)remaining(now) + sec * 1000L; if (r < 1000) r = 1000; endMs = now + r; }
    else if (paused) { long r = (long)leftMs + sec * 1000L; leftMs = r < 1000 ? 1000 : r; }
    else { long r = (long)setSec + sec; setSec = r < 0 ? 0 : (r > 86399 ? 86399 : r); }
  }
};
enum TouchEv { T_TAP, T_LONG, T_SWIPE_L, T_SWIPE_R, T_SWIPE_U, T_SWIPE_D };

struct UiStatus {
  bool wifi = false;       // connected to Wi-Fi
  bool setupMode = false;  // hotspot running, no Wi-Fi saved
  bool timeOk = false;     // clock has been set
  bool syncing = false;
  bool syncProblem = false;
  char apName[32] = "";
  char ip[20] = "";
  char host[32] = "";
  bool apOn = false;
  int rssi = 0;
  char ssid[33] = "";
  char mac[18] = "";
  char ver[16] = "";
  bool resistive = false;
  uint32_t uptime = 0, heapKB = 0, psramKB = 0;
  // firmware updates
  bool updAvail = false;   // a newer release is on GitHub
  bool updPrompt = false;  // show the "update available" box
  bool updChecking = false;
  char updVer[16] = "";
  char updErr[48] = "";
};

struct Ui {
  int page = PG_CLOCK;
  Timer tm;
  int binPillX0 = 0, binPillX1 = 0, tmPillX0 = 0, tmPillX1 = 0;  // header pills (set while drawing)
  int calOffset = 0;       // months from the current one
  int32_t selDay = 0;      // tapped day on the calendar
  uint32_t selUntil = 0;
  char toast[48] = "";
  uint32_t toastUntil = 0;
  uint32_t ms = 0;         // set by caller each frame

  void draw(Gfx &g, Data &d, const Settings &s, const Now &now, const UiStatus &st);
  // returns a UiAct
  int touch(TouchEv ev, int x, int y, Data &d, Settings &s, const Now &now, const UiStatus &st, int W, int H);
  void showToast(const char *t, uint32_t dur = 2500);

  // special screens
  static void drawSetup(Gfx &g, const UiStatus &st);
  static void drawCalib(Gfx &g, int step, int tx, int ty);
  static void drawMessage(Gfx &g, const char *title, const char *line1, const char *line2, int progress = -1);
};
