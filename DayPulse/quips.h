// DayPulse - message styles for the bin panel: Classic (no jokes), Funny, Vulgar (swears at you).
#pragma once
#include <stdint.h>

enum { STYLE_CLASSIC = 0, STYLE_FUNNY = 1, STYLE_VULGAR = 2 };

enum Quip {
  Q_RELAXED,    // bin night is days away
  Q_SOON,       // 1-3 days
  Q_TOMORROW,   // bin night is tomorrow
  Q_FINAL,      // final few hours
  Q_GREEN,      // green bin going out
  Q_RECYCLE,    // recycling going out
  Q_NIGHT_TITLE, Q_NIGHT_SUB,
  Q_LATE,       // bin night, after 9pm and still not out
  Q_MIDNIGHT,   // after midnight and still not out
  Q_OUT_TITLE, Q_OUT_SUB,
  Q_IN_TITLE, Q_IN_SUB,
  Q_TOAST_OUT, Q_TOAST_IN, Q_TOAST_UNDO, Q_TOAST_EARLY, Q_TOAST_NOTYET,
  Q_TIMER_T,    // time's up title
  Q_COUNT
};

// Rotating pick (changes every `periodMs`), for style 1 or 2. Returns nullptr for Classic.
const char *quipAt(int kind, int style, uint32_t ms, uint32_t periodMs = 8000);
// Random pick, for toasts.
const char *quipRandom(int kind, int style);
// Lists, for the preview/fit tests
int quipCount(int kind, int style);
const char *quipGet(int kind, int style, int i);
