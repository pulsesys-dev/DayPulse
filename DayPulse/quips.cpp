#include "quips.h"
#include <stdlib.h>

#define L(...) {__VA_ARGS__, nullptr}
struct List { const char *s[10]; };

// ---------------- Funny ----------------
static const List FUNNY[Q_COUNT] = {
  /* RELAXED */ L("Plenty of time. Go touch grass.", "Bins currently off duty.", "Nothing to see here. Yet.", "Relax. I'm watching the bins."),
  /* SOON */    L("The wheelies can sense it.", "I've got this. You're welcome.", "Bin night approaches...", "Start the mental prep."),
  /* TOMORROW */L("Stretch those wheeling arms.", "Rest up. Big night ahead.", "Tomorrow: you vs. the kerb.", "Don't make plans. Bin night."),
  /* FINAL */   L("Thongs on standby.", "Warming up the wheels...", "Almost go time.", "Final countdown. Doo-doo-doo."),
  /* GREEN */   L("Green week. Mow the lawn first?", "Clippings, assemble!", "Green week. Garden's calling."),
  /* RECYCLE */ L("Yellow lid week. Squash the boxes.", "Recycling week. Rinse the jars.", "Yellow week. Flatten 'em."),
  /* NIGHT_T */ L("IT'S BIN NIGHT", "BIN NIGHT!", "Bins. Kerb. Now.", "Roll 'em out"),
  /* NIGHT_S */ L("The neighbours already did theirs.", "The truck waits for no one.", "Go on. I'll wait.", "Put the bins out"),
  /* LATE */    L("Still here. Still flashing.", "Bed can wait. Bins can't.", "Tick tock, bin o'clock.", "The truck comes early..."),
  /* MIDNIGHT */L("It's past midnight. Seriously.", "Pyjamas are fine. GO.", "Last chance, night owl.", "The truck is coming. Soon."),
  /* OUT_T */   L("Bins are out", "Absolute legend", "Mission complete", "Kerb conquered"),
  /* OUT_S */   L("The truck salutes you.", "Feet up. You earned it.", "Street cred: restored.", "Neighbours: impressed."),
  /* IN_T */    L("BRING THEM IN", "Rescue the bins", "Bins home time"),
  /* IN_S */    L("Don't be that house.", "The street is judging.", "They miss you.", "Collection's done"),
  /* T_OUT */   L("Legend!", "Bin hero!", "Too easy!", "Bins out. Legend."),
  /* T_IN */    L("Bins are home. Nice.", "Tidy kerb, tidy mind.", "Done and dusted."),
  /* T_UNDO */  L("Undone. Sneaky."),
  /* T_EARLY */ L("Keen bean!"),
  /* T_NOTYET */L("Not bin night yet", "Easy tiger. Not yet.", "Patience, grasshopper."),
  /* TIMER_T */ L("TIME'S UP!", "DING DING DING", "TIMER'S DONE", "BEEP BEEP, HUMAN"),
};

// ---------------- Vulgar: swears at you. Not for the kids' room. ----------------
static const List VULGAR[Q_COUNT] = {
  /* RELAXED */ L("Days away. Relax, ya lazy sod.", "Bins are off duty. Piss off.", "Nothing to do. Shocking, I know.", "Go outside, ya pale bastard."),
  /* SOON */    L("Bin night's coming, dickhead.", "Don't you fucking forget.", "I'm watching you, ya slacker.", "Brace yaself, princess."),
  /* TOMORROW */L("Tomorrow. Don't fuck it up.", "I'm the reminder, ya numpty.", "Big night tomorrow, ya grub.", "Set a bloody alarm."),
  /* FINAL */   L("Thongs on, arsehole.", "Clock's ticking, fuckwit.", "Nearly time. Get ready, ya sloth.", "Off the couch soon, mate."),
  /* GREEN */   L("Mow the lawn, ya hairy bastard.", "Green week. Do the bloody garden.", "Clippings won't bin themselves."),
  /* RECYCLE */ L("Rinse ya bloody jars, grub.", "Squash the boxes, ya animal.", "Yellow week. Sort ya shit out."),
  /* NIGHT_T */ L("OI, DICKHEAD!", "MOVE YA ARSE", "BIN NIGHT, FFS", "IT'S BIN NIGHT"),
  /* NIGHT_S */ L("Put the fucking bins out.", "Your bins smell better than you.", "Up ya get, lazy bastard.", "Neighbours did it. Useless."),
  /* LATE */    L("Still not out? Useless sod.", "I'll flash all bloody night, mate.", "Get off ya phone. Bins.", "Seriously? Still?"),
  /* MIDNIGHT */L("Past midnight, ya absolute walnut.", "Undies are fine. GO, ya muppet.", "Truck's coming, ya drongo.", "Christ almighty. BINS."),
  /* OUT_T */   L("About bloody time", "Well fuck me", "Bins are out", "Miracles happen"),
  /* OUT_S */   L("Even a broken clock, eh?", "Don't let it go to ya head.", "Gold star, ya lazy bugger.", "Took ya long enough."),
  /* IN_T */    L("BINS IN, YA GRUB", "OI! BINS IN!", "FETCH 'EM, SLACKER"),
  /* IN_S */    L("Street's judging ya, mate.", "Don't be that shithouse.", "They won't walk in, ya drongo.", "Empty bins. Full of shame."),
  /* T_OUT */   L("About time!", "Bloody legend", "Holy shit, ya did it", "Finally!"),
  /* T_IN */    L("Good. Now piss off", "Bins home. Ya did ok", "Took ya long enough"),
  /* T_UNDO */  L("Undone, ya liar."),
  /* T_EARLY */ L("Keen as, ya weirdo"),
  /* T_NOTYET */L("Not yet, ya muppet", "Calm ya tits. Not yet.", "Wrong night, genius."),
  /* TIMER_T */ L("OI! TIME'S UP", "TIME, YA MUPPET", "DONE, DICKHEAD", "GET OFF YA ARSE"),
};

static const List &pickList(int kind, int style) { return style == STYLE_VULGAR ? VULGAR[kind] : FUNNY[kind]; }

int quipCount(int kind, int style) {
  if (style == STYLE_CLASSIC || kind < 0 || kind >= Q_COUNT) return 0;
  const List &l = pickList(kind, style);
  int n = 0; while (n < 10 && l.s[n]) n++;
  return n;
}
const char *quipGet(int kind, int style, int i) { return i < quipCount(kind, style) ? pickList(kind, style).s[i] : nullptr; }

const char *quipAt(int kind, int style, uint32_t ms, uint32_t period) {
  int n = quipCount(kind, style);
  if (!n) return nullptr;
  return pickList(kind, style).s[(ms / period + kind) % n];
}
const char *quipRandom(int kind, int style) {
  int n = quipCount(kind, style);
  if (!n) return nullptr;
  return pickList(kind, style).s[rand() % n];
}
