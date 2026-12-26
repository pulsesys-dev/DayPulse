// DayPulse - Guition JC4827W543 hardware: display, backlight, touch (GT911 or XPT2046).
#pragma once
#include <stdint.h>

bool boardBegin(bool invert);
void boardInvert(bool on);
void boardBacklight(uint8_t pct);
// pushes a logical framebuffer (W x H for the given rotation) to the panel
void boardFlush(const uint16_t *logical, int rotation);
void boardLogicalSize(int rotation, int &w, int &h);

bool touchResistive();
// pressed? returns panel coordinates (480x272, landscape). Resistive needs calibration first.
bool touchRead(int &nx, int &ny);
// raw resistive readings, for calibration
bool touchReadRaw(int &rx, int &ry);
void touchSetCal(const float c[6]);
bool touchHasCal();
void touchSetMirror(bool mx, bool my);
// panel coords -> logical coords for a rotation
void panelToLogical(int rotation, int nx, int ny, int &lx, int &ly);
void logicalToPanel(int rotation, int lx, int ly, int &nx, int &ny);
// solve the 3-point calibration: screen points (sx,sy) touched at raw (rx,ry)
bool calSolve(const int sx[3], const int sy[3], const int rx[3], const int ry[3], float out[6]);
