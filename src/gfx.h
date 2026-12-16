#pragma once
// CPU canvas: everything is drawn into a 32-bit buffer, the GPU (Piglet) just shows it.
// Pixel layout matches GL_RGBA/GL_UNSIGNED_BYTE on little-endian: 0xAABBGGRR.
#include <cstdint>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include "font_gen.h"
#include "ar.h"

static inline uint32_t RGB(int r, int g, int b) { return 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r; }

namespace Col {
static const uint32_t BG = RGB(13, 17, 23);       // GitHub dark
static const uint32_t PANEL = RGB(22, 27, 34);
static const uint32_t PANEL2 = RGB(33, 38, 45);
static const uint32_t BORDER = RGB(48, 54, 61);
static const uint32_t TEXT = RGB(230, 237, 243);
static const uint32_t MUTED = RGB(139, 148, 158);
static const uint32_t ACCENT = RGB(47, 129, 247);
static const uint32_t SEL = RGB(31, 61, 107);
static const uint32_t GREEN = RGB(63, 185, 80);
static const uint32_t YELLOW = RGB(210, 153, 34);
static const uint32_t RED = RGB(248, 81, 73);
static const uint32_t PURPLE = RGB(163, 113, 247);
static const uint32_t PINK = RGB(219, 97, 162);
}

struct Canvas {
  int W = 0, H = 0;
  std::vector<uint32_t> px;
  void init(int w, int h) { W = w; H = h; px.assign((size_t)w * h, Col::BG); }
  void clear(uint32_t c) { std::fill(px.begin(), px.end(), c); }

  void fill(int x, int y, int w, int h, uint32_t c) {
    int x0 = std::max(0, x), y0 = std::max(0, y), x1 = std::min(W, x + w), y1 = std::min(H, y + h);
    for (int j = y0; j < y1; j++) std::fill(&px[(size_t)j * W + x0], &px[(size_t)j * W + x0] + std::max(0, x1 - x0), c);
  }
  static uint32_t mix(uint32_t o, uint32_t c, float a) {
    auto m = [&](int sh) { int A = (o >> sh) & 255, B = (c >> sh) & 255; return (uint32_t)(A + (B - A) * a + 0.5f) << sh; };
    return 0xFF000000u | m(16) | m(8) | m(0);
  }
  void blend(int x, int y, uint32_t c, float a) {
    if (x < 0 || y < 0 || x >= W || y >= H || a <= 0) return;
    uint32_t& o = px[(size_t)y * W + x]; o = a >= 1 ? c : mix(o, c, a);
  }
  // rounded rectangle, anti-aliased corners
  void rrect(int x, int y, int w, int h, int r, uint32_t c) {
    r = std::min(r, std::min(w, h) / 2);
    fill(x, y + r, w, h - 2 * r, c);
    for (int j = 0; j < r; j++) {
      float dy = r - j - 0.5f;
      for (int i = 0; i < r; i++) {
        float dx = r - i - 0.5f, d = std::sqrt(dx * dx + dy * dy), a = std::min(1.f, std::max(0.f, r - d + 0.5f));
        blend(x + i, y + j, c, a); blend(x + w - 1 - i, y + j, c, a);
        blend(x + i, y + h - 1 - j, c, a); blend(x + w - 1 - i, y + h - 1 - j, c, a);
      }
      fill(x + r, y + j, w - 2 * r, 1, c); fill(x + r, y + h - 1 - j, w - 2 * r, 1, c);
    }
  }
  void frame(int x, int y, int w, int h, int r, int t, uint32_t c, uint32_t inner) { rrect(x, y, w, h, r, c); rrect(x + t, y + t, w - 2 * t, h - 2 * t, std::max(0, r - t), inner); }
  void circle(float cx, float cy, float rad, uint32_t c, float ring = 0) {
    for (int y = (int)(cy - rad - 1); y <= (int)(cy + rad + 1); y++)
      for (int x = (int)(cx - rad - 1); x <= (int)(cx + rad + 1); x++) {
        float d = std::sqrt((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
        float a = std::min(1.f, std::max(0.f, rad - d + 0.5f));
        if (ring > 0) a = std::min(a, std::min(1.f, std::max(0.f, d - (rad - ring) + 0.5f)));
        blend(x, y, c, a);
      }
  }
  void line(float x0, float y0, float x1, float y1, float t, uint32_t c) {
    int minx = (int)std::floor(std::min(x0, x1) - t), maxx = (int)std::ceil(std::max(x0, x1) + t);
    int miny = (int)std::floor(std::min(y0, y1) - t), maxy = (int)std::ceil(std::max(y0, y1) + t);
    float dx = x1 - x0, dy = y1 - y0, L2 = dx * dx + dy * dy;
    for (int y = miny; y <= maxy; y++) for (int x = minx; x <= maxx; x++) {
      float px_ = x + 0.5f, py_ = y + 0.5f, u = L2 > 0 ? ((px_ - x0) * dx + (py_ - y0) * dy) / L2 : 0; u = std::max(0.f, std::min(1.f, u));
      float qx = x0 + u * dx - px_, qy = y0 + u * dy - py_, d = std::sqrt(qx * qx + qy * qy);
      blend(x, y, c, std::min(1.f, std::max(0.f, t / 2 - d + 0.5f)));
    }
  }

  // ---------- text ----------
  static const FGlyph* find(const FFont& f, uint32_t cp) {
    int lo = 0, hi = f.n - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; if (f.g[m].cp == cp) return &f.g[m]; if (f.g[m].cp < cp) lo = m + 1; else hi = m - 1; }
    return nullptr;
  }
  // mono font falls back to the UI font for Arabic etc.
  static const FGlyph* glyph(const FFont& f, uint32_t cp, const FFont** from) {
    *from = &f; const FGlyph* g = find(f, cp); if (g) return g;
    if (&f == &FONT_C) { *from = &FONT_S; g = find(FONT_S, cp); if (g) return g; *from = &f; }
    if (cp == '\t') return find(f, ' ');
    return find(f, '?');
  }
  static std::vector<uint32_t> vis(const std::string& s) { return AR::visual(s.c_str()); }
  static int adv(const FFont& f, uint32_t cp) {
    const FFont* src; const FGlyph* g = glyph(f, cp, &src);
    if (&f == &FONT_C) { const FGlyph* sp = find(f, ' '); return sp ? (sp->adv16 + 8) / 16 : f.size / 2; } // keep monospace grid
    return g ? (g->adv16 + 8) / 16 : f.size / 3;
  }
  static int width(const FFont& f, const std::string& s) { int w = 0; for (uint32_t cp : vis(s)) w += adv(f, cp); return w; }
  // y = top of the line box; returns pen x at the end
  int textVis(const FFont& f, int x, int y, const std::vector<uint32_t>& cps, uint32_t c, int clipR = 1 << 30) {
    int base = y + f.asc;
    for (uint32_t cp : cps) {
      int a = adv(f, cp); if (x + a > clipR) break;
      const FFont* src; const FGlyph* g = glyph(f, cp, &src);
      if (g && g->w) {
        const uint8_t* s = FDATA + g->off; int gx = x + g->bx, gy = base - g->by;
        if (src != &f) gx = x + (a - g->w) / 2;
        for (int j = 0; j < g->h; j++) {
          int yy = gy + j; if (yy < 0 || yy >= H) continue;
          for (int i = 0; i < g->w; i++) { uint8_t v = s[j * g->w + i]; if (v) blend(gx + i, yy, c, v / 255.f); }
        }
      }
      x += a;
    }
    return x;
  }
  int text(const FFont& f, int x, int y, const std::string& s, uint32_t c, int maxW = 1 << 30) {
    auto v = vis(s);
    if (maxW < (1 << 29) && width(f, s) > maxW) { // ellipsize
      int ell = adv(f, 0x2026), w = 0; std::vector<uint32_t> o;
      for (uint32_t cp : v) { int a = adv(f, cp); if (w + a + ell > maxW) break; o.push_back(cp); w += a; }
      o.push_back(0x2026); v = o;
    }
    return textVis(f, x, y, v, c);
  }
  void textR(const FFont& f, int xr, int y, const std::string& s, uint32_t c, int maxW = 1 << 30) { int w = std::min(maxW, width(f, s)); text(f, xr - w, y, s, c, maxW); }
  void textC(const FFont& f, int cx, int y, const std::string& s, uint32_t c) { text(f, cx - width(f, s) / 2, y, s, c); }
};

// UTF-8 helpers
static inline int u8len(unsigned char c) { return c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 4; }
static inline bool hasRtl(const std::string& s) { for (uint32_t c : AR::utf8(s.c_str())) if (AR::isAr(c)) return true; return false; }

// word-wraps one logical line into pieces that fit maxW pixels
static std::vector<std::string> wrapLine(const FFont& f, const std::string& s, int maxW) {
  std::vector<std::string> out; std::string cur; int w = 0; size_t lastSp = std::string::npos; int wAtSp = 0;
  for (size_t i = 0; i < s.size();) {
    int n = u8len((unsigned char)s[i]); std::string ch = s.substr(i, n); i += n;
    uint32_t cp = AR::utf8(ch.c_str()).empty() ? '?' : AR::utf8(ch.c_str())[0];
    int a = Canvas::adv(f, cp);
    if (w + a > maxW && !cur.empty()) {
      if (lastSp != std::string::npos && lastSp > 0 && &f != &FONT_C) {
        out.push_back(cur.substr(0, lastSp)); cur = cur.substr(lastSp + 1); w -= wAtSp + Canvas::adv(f, ' ');
      } else { out.push_back(cur); cur.clear(); w = 0; }
      lastSp = std::string::npos;
    }
    if (ch == " ") { lastSp = cur.size(); wAtSp = w; }
    cur += ch; w += a;
  }
  out.push_back(cur);
  return out;
}
