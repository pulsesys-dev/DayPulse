// DayPulse - Wi-Fi, settings storage, web page, syncing, firmware updates, USB setup.
#pragma once
#include <ArduinoJson.h>
#include "model.h"
#include "ui.h"

extern Settings S;
extern Data D;
extern UiStatus ST;

void lockData();
void unlockData();

void storeBegin();             // mounts storage, loads settings + cached data
void saveSettings();
void saveData();
void settingsToJson(JsonObject o);
bool settingsFromJson(JsonObjectConst o);  // returns true if bin settings changed
void saveCal(const float c[6]);
bool loadCal(float c[6]);

void netBegin();
void netLoop();                // web server, captive DNS, USB setup commands
bool nowLocal(Now &n);         // false until the clock is set
void requestSync(bool bins, bool cal);
void requestUpdateCheck();
bool installUpdate();          // download the GitHub release and restart (blocking, shows progress)

// set by the web page / USB, handled by the main loop
extern volatile bool gRedraw, gCalibrate, gRotationChanged, gInstall;
// firmware upload progress (-1 = idle)
extern volatile int gOtaPct;
