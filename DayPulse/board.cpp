#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Arduino_GFX_Library.h>
#include "board.h"
#include "config.h"

static Arduino_DataBus *bus = nullptr;
static Arduino_GFX *panel = nullptr;
static uint16_t *native = nullptr;  // rotated copy for portrait / flipped modes
static bool resistive = false;
static uint8_t gtAddr = 0;
static float cal[6] = {0, 0, 0, 0, 0, 0};
static bool hasCal = false;
static bool mirX = false, mirY = false;
static SPIClass rtpSpi(HSPI);

// ---------------- display ----------------
bool boardBegin(bool invert) {
  ledcAttach(LCD_BL, 5000, 8);
  ledcWrite(LCD_BL, 0);
  bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCK, LCD_D0, LCD_D1, LCD_D2, LCD_D3);
  panel = new Arduino_NV3041A(bus, GFX_NOT_DEFINED, 0, true);
  if (!panel->begin(LCD_SPEED_HZ)) { Serial.println("[lcd] begin failed"); return false; }
  panel->fillScreen(0);
  if (invert) panel->invertDisplay(true);
  native = (uint16_t *)heap_caps_malloc(LCD_W * LCD_H * 2, MALLOC_CAP_SPIRAM);

  // ---- touch: try the GT911 first (C boards); otherwise it's the XPT2046 (R boards)
  pinMode(CTP_INT, OUTPUT); digitalWrite(CTP_INT, LOW);
  pinMode(CTP_RST, OUTPUT); digitalWrite(CTP_RST, LOW);
  delay(11);
  digitalWrite(CTP_RST, HIGH);
  delay(6);
  pinMode(CTP_INT, INPUT);
  delay(60);
  Wire.begin(CTP_SDA, CTP_SCL, 400000);
  for (uint8_t a : {0x5D, 0x14}) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { gtAddr = a; break; }
  }
  if (gtAddr) {
    Serial.printf("[touch] GT911 capacitive at 0x%02X\n", gtAddr);
  } else {
    Wire.end();
    resistive = true;
    pinMode(RTP_IRQ, INPUT_PULLUP);
    pinMode(RTP_CS, OUTPUT); digitalWrite(RTP_CS, HIGH);
    rtpSpi.begin(RTP_SCK, RTP_MISO, RTP_MOSI, -1);
    Serial.println("[touch] no GT911 found: using XPT2046 resistive");
  }
  return true;
}

void boardInvert(bool on) { if (panel) panel->invertDisplay(on); }

void boardBacklight(uint8_t pct) {
  if (pct > 100) pct = 100;
  // a gentle curve so low settings are usable
  uint32_t v = (uint32_t)pct * pct * 255 / 10000;
  if (pct && v < 3) v = 3;
  ledcWrite(LCD_BL, v);
}

void boardLogicalSize(int r, int &w, int &h) {
  if (r & 1) { w = LCD_H; h = LCD_W; } else { w = LCD_W; h = LCD_H; }
}

void logicalToPanel(int r, int lx, int ly, int &nx, int &ny) {
  switch (r & 3) {
    case 0: nx = lx; ny = ly; break;
    case 1: nx = ly; ny = LCD_H - 1 - lx; break;
    case 2: nx = LCD_W - 1 - lx; ny = LCD_H - 1 - ly; break;
    default: nx = LCD_W - 1 - ly; ny = lx; break;
  }
}
void panelToLogical(int r, int nx, int ny, int &lx, int &ly) {
  switch (r & 3) {
    case 0: lx = nx; ly = ny; break;
    case 1: lx = LCD_H - 1 - ny; ly = nx; break;
    case 2: lx = LCD_W - 1 - nx; ly = LCD_H - 1 - ny; break;
    default: lx = ny; ly = LCD_W - 1 - nx; break;
  }
}

void boardFlush(const uint16_t *lg, int r) {
  if (!panel) return;
  r &= 3;
  if (r == 0 || !native) { panel->draw16bitRGBBitmap(0, 0, (uint16_t *)lg, LCD_W, LCD_H); return; }
  if (r == 2) {
    const uint16_t *s = lg + LCD_W * LCD_H - 1;
    for (int i = 0; i < LCD_W * LCD_H; i++) native[i] = *s--;
  } else {
    // logical is LCD_H wide, LCD_W tall
    for (int ny = 0; ny < LCD_H; ny++) {
      uint16_t *d = native + ny * LCD_W;
      if (r == 1) { int lx = LCD_H - 1 - ny; for (int nx = 0; nx < LCD_W; nx++) d[nx] = lg[nx * LCD_H + lx]; }
      else { int lx = ny; for (int nx = 0; nx < LCD_W; nx++) d[nx] = lg[(LCD_W - 1 - nx) * LCD_H + lx]; }
    }
  }
  panel->draw16bitRGBBitmap(0, 0, native, LCD_W, LCD_H);
}

// ---------------- touch ----------------
bool touchResistive() { return resistive; }
void touchSetMirror(bool mx, bool my) { mirX = mx; mirY = my; }
void touchSetCal(const float c[6]) { memcpy(cal, c, sizeof cal); hasCal = c[0] != 0 || c[1] != 0; }
bool touchHasCal() { return hasCal; }

static bool gtRead(uint16_t reg, uint8_t *buf, int n) {
  Wire.beginTransmission(gtAddr);
  Wire.write(reg >> 8); Wire.write(reg & 0xFF);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)gtAddr, n) != n) return false;
  for (int i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}
static void gtWrite(uint16_t reg, uint8_t v) {
  Wire.beginTransmission(gtAddr);
  Wire.write(reg >> 8); Wire.write(reg & 0xFF); Wire.write(v);
  Wire.endTransmission();
}

static uint16_t xpt(uint8_t cmd) {
  rtpSpi.transfer(cmd);
  return rtpSpi.transfer16(0) >> 3;
}
static int median5(int *v) {
  for (int i = 1; i < 5; i++) { int t = v[i], j = i - 1; while (j >= 0 && v[j] > t) { v[j + 1] = v[j]; j--; } v[j + 1] = t; }
  return v[2];
}

bool touchReadRaw(int &rx, int &ry) {
  if (!resistive) return false;
  rtpSpi.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
  digitalWrite(RTP_CS, LOW);
  int z1 = xpt(0xB1), z2 = xpt(0xC1);
  int z = z1 + 4095 - z2;
  int xs[5], ys[5];
  for (int i = 0; i < 5; i++) { xs[i] = xpt(0xD1); ys[i] = xpt(0x91); }
  xpt(0xD0);  // power down, IRQ on
  digitalWrite(RTP_CS, HIGH);
  rtpSpi.endTransaction();
  if (z < 350) return false;
  rx = median5(xs); ry = median5(ys);
  return rx > 50 && rx < 4050 && ry > 50 && ry < 4050;
}

bool touchRead(int &nx, int &ny) {
  if (resistive) {
    int rx, ry;
    if (!hasCal || !touchReadRaw(rx, ry)) return false;
    nx = (int)(cal[0] * rx + cal[1] * ry + cal[2]);
    ny = (int)(cal[3] * rx + cal[4] * ry + cal[5]);
  } else {
    static bool down = false; static int lx = 0, ly = 0;
    uint8_t st;
    if (!gtRead(0x814E, &st, 1)) return false;
    if (st & 0x80) {
      uint8_t n = st & 0x0F;
      if (n > 0 && n <= 5) {
        uint8_t b[4];
        if (gtRead(0x8150, b, 4)) { lx = b[0] | (b[1] << 8); ly = b[2] | (b[3] << 8); down = true; }
      } else down = false;
      gtWrite(0x814E, 0);
    }
    if (!down) return false;
    nx = lx; ny = ly;
  }
  if (mirX) nx = LCD_W - 1 - nx;
  if (mirY) ny = LCD_H - 1 - ny;
  if (nx < 0) nx = 0; if (nx >= LCD_W) nx = LCD_W - 1;
  if (ny < 0) ny = 0; if (ny >= LCD_H) ny = LCD_H - 1;
  return true;
}

// Solve [rx ry 1] * [a b c] = sx (and the same for sy) for 3 points.
bool calSolve(const int sx[3], const int sy[3], const int rx[3], const int ry[3], float out[6]) {
  double M[3][3] = {{(double)rx[0], (double)ry[0], 1}, {(double)rx[1], (double)ry[1], 1}, {(double)rx[2], (double)ry[2], 1}};
  double det = M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) +
               M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]);
  if (fabs(det) < 1e-3) return false;
  double inv[3][3];
  inv[0][0] = (M[1][1] * M[2][2] - M[1][2] * M[2][1]) / det;
  inv[0][1] = (M[0][2] * M[2][1] - M[0][1] * M[2][2]) / det;
  inv[0][2] = (M[0][1] * M[1][2] - M[0][2] * M[1][1]) / det;
  inv[1][0] = (M[1][2] * M[2][0] - M[1][0] * M[2][2]) / det;
  inv[1][1] = (M[0][0] * M[2][2] - M[0][2] * M[2][0]) / det;
  inv[1][2] = (M[0][2] * M[1][0] - M[0][0] * M[1][2]) / det;
  inv[2][0] = (M[1][0] * M[2][1] - M[1][1] * M[2][0]) / det;
  inv[2][1] = (M[0][1] * M[2][0] - M[0][0] * M[2][1]) / det;
  inv[2][2] = (M[0][0] * M[1][1] - M[0][1] * M[1][0]) / det;
  for (int k = 0; k < 3; k++) {
    out[k] = (float)(inv[k][0] * sx[0] + inv[k][1] * sx[1] + inv[k][2] * sx[2]);
    out[3 + k] = (float)(inv[k][0] * sy[0] + inv[k][1] * sy[1] + inv[k][2] * sy[2]);
  }
  return true;
}
