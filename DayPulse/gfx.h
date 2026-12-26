// DayPulse - small anti-aliased drawing library over an RGB565 framebuffer.
// Portable: used on the board and in the desktop preview tool.
#pragma once
#include <stdint.h>
#include <string.h>

struct Glyph { uint32_t off; uint8_t w, h; int8_t xo, yo; uint8_t adv; };
struct Font { const uint8_t *bmp; const Glyph *g; uint8_t first, last; uint8_t ascent, descent; };

enum Align : uint8_t { LEFT, CENTER, RIGHT };

static inline uint16_t RGB(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
uint16_t mix565(uint16_t bg, uint16_t fg, uint8_t a /*0-255*/);

class Gfx {
public:
  int W = 0, H = 0;
  uint16_t *buf = nullptr;
  // optional clip rectangle
  int cx0 = 0, cy0 = 0, cx1 = 0, cy1 = 0;

  void attach(uint16_t *b, int w, int h) { buf = b; W = w; H = h; noClip(); }
  void noClip() { cx0 = 0; cy0 = 0; cx1 = W; cy1 = H; }
  void clip(int x, int y, int w, int h);

  void clear(uint16_t c);
  void pixel(int x, int y, uint16_t c, uint8_t a = 255);
  void fillRect(int x, int y, int w, int h, uint16_t c, uint8_t a = 255);
  void hline(int x, int y, int w, uint16_t c) { fillRect(x, y, w, 1, c); }
  void vline(int x, int y, int h, uint16_t c) { fillRect(x, y, 1, h, c); }
  void fillRound(int x, int y, int w, int h, int r, uint16_t c, uint8_t a = 255);
  void strokeRound(int x, int y, int w, int h, int r, int t, uint16_t c);
  void fillCircle(float cx, float cy, float r, uint16_t c, uint8_t a = 255);
  void ring(float cx, float cy, float r, float t, uint16_t c);
  void line(float x0, float y0, float x1, float y1, float t, uint16_t c);
  // trapezoid with flat top and bottom, AA on the slanted sides
  void fillTrap(float y0, float y1, float xl0, float xr0, float xl1, float xr1, uint16_t c);
  void gradientV(int x, int y, int w, int h, uint16_t top, uint16_t bottom);

  int text(const Font &f, int x, int baseline, const char *s, uint16_t c, Align al = LEFT);
  int textW(const Font &f, const char *s);
  // draws text shrinking nothing, but cuts with "..." if wider than maxW
  int textFit(const Font &f, int x, int baseline, const char *s, uint16_t c, int maxW, Align al = LEFT);
  int lineH(const Font &f) { return f.ascent + f.descent; }

private:
  void glyph(const Font &f, const Glyph &g, int x, int baseline, uint16_t c);
  inline bool in(int x, int y) { return x >= cx0 && y >= cy0 && x < cx1 && y < cy1; }
};
