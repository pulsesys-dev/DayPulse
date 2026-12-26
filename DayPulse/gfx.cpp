#include "gfx.h"
#include <math.h>

uint16_t mix565(uint16_t bg, uint16_t fg, uint8_t a) {
  if (a >= 250) return fg;
  if (a <= 4) return bg;
  uint32_t A = (a + 4) >> 3;  // 0..32
  uint32_t b = (bg | ((uint32_t)bg << 16)) & 0x07E0F81F;
  uint32_t f = (fg | ((uint32_t)fg << 16)) & 0x07E0F81F;
  uint32_t r = ((((f - b) * A) >> 5) + b) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}

static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

void Gfx::clip(int x, int y, int w, int h) {
  cx0 = x < 0 ? 0 : x; cy0 = y < 0 ? 0 : y;
  cx1 = x + w > W ? W : x + w; cy1 = y + h > H ? H : y + h;
}

void Gfx::clear(uint16_t c) { for (int i = 0; i < W * H; i++) buf[i] = c; }

void Gfx::pixel(int x, int y, uint16_t c, uint8_t a) {
  if (!in(x, y) || !a) return;
  uint16_t &p = buf[y * W + x];
  p = mix565(p, c, a);
}

void Gfx::fillRect(int x, int y, int w, int h, uint16_t c, uint8_t a) {
  int x0 = x < cx0 ? cx0 : x, y0 = y < cy0 ? cy0 : y;
  int x1 = x + w > cx1 ? cx1 : x + w, y1 = y + h > cy1 ? cy1 : y + h;
  if (x0 >= x1 || y0 >= y1) return;
  for (int yy = y0; yy < y1; yy++) {
    uint16_t *p = buf + yy * W + x0;
    if (a >= 250) for (int xx = x0; xx < x1; xx++) *p++ = c;
    else for (int xx = x0; xx < x1; xx++, p++) *p = mix565(*p, c, a);
  }
}

void Gfx::gradientV(int x, int y, int w, int h, uint16_t top, uint16_t bottom) {
  for (int i = 0; i < h; i++) fillRect(x, y + i, w, 1, mix565(top, bottom, (uint8_t)(i * 255 / (h > 1 ? h - 1 : 1))));
}

// coverage of a rounded rect at pixel centre (px+.5, py+.5)
static float rrCover(float px, float py, float x, float y, float w, float h, float r) {
  float cx = clampf(px, x + r, x + w - r), cy = clampf(py, y + r, y + h - r);
  float dx = px - cx, dy = py - cy;
  float d = sqrtf(dx * dx + dy * dy);
  return clampf(r - d + 0.5f, 0, 1);
}

void Gfx::fillRound(int x, int y, int w, int h, int r, uint16_t c, uint8_t a) {
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  if (r <= 0) { fillRect(x, y, w, h, c, a); return; }
  fillRect(x, y + r, w, h - 2 * r, c, a);
  fillRect(x + r, y, w - 2 * r, r, c, a);
  fillRect(x + r, y + h - r, w - 2 * r, r, c, a);
  for (int yy = 0; yy < r; yy++)
    for (int xx = 0; xx < r; xx++) {
      float cov = rrCover(xx + .5f, yy + .5f, 0, 0, (float)w, (float)h, (float)r);
      uint8_t al = (uint8_t)(cov * a);
      pixel(x + xx, y + yy, c, al);
      pixel(x + w - 1 - xx, y + yy, c, al);
      pixel(x + xx, y + h - 1 - yy, c, al);
      pixel(x + w - 1 - xx, y + h - 1 - yy, c, al);
    }
}

void Gfx::strokeRound(int x, int y, int w, int h, int r, int t, uint16_t c) {
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  for (int yy = y; yy < y + h; yy++) {
    bool edgeRow = (yy < y + r + t) || (yy >= y + h - r - t);
    for (int xx = x; xx < x + w; xx++) {
      if (!edgeRow && xx >= x + t + 1 && xx < x + w - t - 1) { xx = x + w - t - 2; continue; }
      float px = xx + .5f, py = yy + .5f;
      float o = rrCover(px, py, (float)x, (float)y, (float)w, (float)h, (float)r);
      float ir = r - t > 0 ? (float)(r - t) : 0.f;
      float i = rrCover(px, py, (float)(x + t), (float)(y + t), (float)(w - 2 * t), (float)(h - 2 * t), ir);
      float cov = o - i;
      if (cov > 0.01f) pixel(xx, yy, c, (uint8_t)(cov * 255));
    }
  }
}

void Gfx::fillCircle(float cx, float cy, float r, uint16_t c, uint8_t a) {
  int x0 = (int)floorf(cx - r - 1), x1 = (int)ceilf(cx + r + 1);
  int y0 = (int)floorf(cy - r - 1), y1 = (int)ceilf(cy + r + 1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float dx = x + .5f - cx, dy = y + .5f - cy;
      float cov = clampf(r - sqrtf(dx * dx + dy * dy) + .5f, 0, 1);
      if (cov > 0) pixel(x, y, c, (uint8_t)(cov * a));
    }
}

void Gfx::ring(float cx, float cy, float r, float t, uint16_t c) {
  int x0 = (int)floorf(cx - r - 1), x1 = (int)ceilf(cx + r + 1);
  int y0 = (int)floorf(cy - r - 1), y1 = (int)ceilf(cy + r + 1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float dx = x + .5f - cx, dy = y + .5f - cy;
      float d = sqrtf(dx * dx + dy * dy);
      float cov = clampf(r - d + .5f, 0, 1) - clampf(r - t - d + .5f, 0, 1);
      if (cov > 0) pixel(x, y, c, (uint8_t)(cov * 255));
    }
}

void Gfx::line(float x0, float y0, float x1, float y1, float t, uint16_t c) {
  float hw = t / 2;
  int bx0 = (int)floorf(fminf(x0, x1) - hw - 1), bx1 = (int)ceilf(fmaxf(x0, x1) + hw + 1);
  int by0 = (int)floorf(fminf(y0, y1) - hw - 1), by1 = (int)ceilf(fmaxf(y0, y1) + hw + 1);
  float vx = x1 - x0, vy = y1 - y0, L2 = vx * vx + vy * vy;
  for (int y = by0; y <= by1; y++)
    for (int x = bx0; x <= bx1; x++) {
      float px = x + .5f - x0, py = y + .5f - y0;
      float k = L2 > 0 ? clampf((px * vx + py * vy) / L2, 0, 1) : 0;
      float dx = px - k * vx, dy = py - k * vy;
      float cov = clampf(hw - sqrtf(dx * dx + dy * dy) + .5f, 0, 1);
      if (cov > 0) pixel(x, y, c, (uint8_t)(cov * 255));
    }
}

void Gfx::fillTrap(float y0, float y1, float xl0, float xr0, float xl1, float xr1, uint16_t c) {
  for (int y = (int)floorf(y0); y < (int)ceilf(y1); y++) {
    float t = (y + .5f - y0) / (y1 - y0);
    if (t < 0 || t > 1) continue;
    float xl = xl0 + (xl1 - xl0) * t, xr = xr0 + (xr1 - xr0) * t;
    for (int x = (int)floorf(xl); x <= (int)ceilf(xr); x++) {
      float cov = clampf(x + 1 - xl, 0, 1) * clampf(xr - x, 0, 1);
      if (cov > 0) pixel(x, y, c, (uint8_t)(cov * 255));
    }
  }
}

void Gfx::glyph(const Font &f, const Glyph &g, int x, int baseline, uint16_t c) {
  const uint8_t *p = f.bmp + g.off;
  int gx = x + g.xo, gy = baseline + g.yo;
  int n = 0;
  for (int yy = 0; yy < g.h; yy++)
    for (int xx = 0; xx < g.w; xx++, n++) {
      uint8_t v = (n & 1) ? (p[n >> 1] & 15) : (p[n >> 1] >> 4);
      if (v) pixel(gx + xx, gy + yy, c, (uint8_t)(v * 17));
    }
}

static int glyphIndex(const Font &f, unsigned char ch) {
  if (ch < f.first || ch > f.last) return -1;
  return ch - f.first;
}

int Gfx::textW(const Font &f, const char *s) {
  int w = 0;
  for (; *s; s++) { int i = glyphIndex(f, (unsigned char)*s); if (i >= 0) w += f.g[i].adv; }
  return w;
}

int Gfx::text(const Font &f, int x, int baseline, const char *s, uint16_t c, Align al) {
  int w = textW(f, s);
  if (al == CENTER) x -= w / 2;
  else if (al == RIGHT) x -= w;
  for (; *s; s++) {
    int i = glyphIndex(f, (unsigned char)*s);
    if (i < 0) continue;
    glyph(f, f.g[i], x, baseline, c);
    x += f.g[i].adv;
  }
  return w;
}

int Gfx::textFit(const Font &f, int x, int baseline, const char *s, uint16_t c, int maxW, Align al) {
  if (textW(f, s) <= maxW) return text(f, x, baseline, s, c, al);
  char tmp[96];
  size_t n = strlen(s);
  if (n > sizeof(tmp) - 4) n = sizeof(tmp) - 4;
  memcpy(tmp, s, n);
  while (n > 0) {
    tmp[n] = 0;
    strcat(tmp, "...");
    if (textW(f, tmp) <= maxW) break;
    n--;
    while (n > 0 && tmp[n - 1] == ' ') n--;
  }
  return text(f, x, baseline, tmp, c, al);
}
