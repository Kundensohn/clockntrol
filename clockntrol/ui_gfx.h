// ============================================================
//  ui_gfx.h – kleine 2D-Zeichenroutinen für die runden 240×240-Displays
//
//  Zeichnet in einen RGB565-Bildspeicher (UiFb). Alles ist weich gezeichnet
//  (Kreise, Bögen, Knöpfe, Schrift) und wird über den vorhandenen Inhalt
//  geblendet. Keine Abhängigkeit von Arduino, deshalb auch am PC testbar.
// ============================================================
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "ui_font.h"

#define UI_W 240
#define UI_H 240
#define UI_CQ 2.4f                        // 1 cqw bzw. 1 cqh in Pixeln (240 / 100)

#ifndef UI_ALLOC
#define UI_ALLOC(n) malloc(n)
#endif

struct UiFb {
  uint16_t* p = nullptr;                  // 240×240, RGB565 (native Byte-Reihenfolge)
  uint32_t amul = 255;                    // globale Deckkraft 0..255 (für gedämpfte Nachbaranzeigen)
};

// ---- Farben ----
static float uiHueRot = 0, uiSat = 1;     // wie das CSS-Filter des Designs: hue-rotate, saturate
static float uiM[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};

static inline void uiSetTint(float rotDeg, float sat) {
  uiHueRot = rotDeg; uiSat = sat;
  float c = cosf(rotDeg * 0.01745329f), s = sinf(rotDeg * 0.01745329f);
  float h[9] = { 0.213f + c * 0.787f - s * 0.213f, 0.715f - c * 0.715f - s * 0.715f, 0.072f - c * 0.072f + s * 0.928f,
                 0.213f - c * 0.213f + s * 0.143f, 0.715f + c * 0.285f + s * 0.140f, 0.072f - c * 0.072f - s * 0.283f,
                 0.213f - c * 0.213f - s * 0.787f, 0.715f - c * 0.715f + s * 0.715f, 0.072f + c * 0.928f + s * 0.072f };
  float a[9] = { 0.213f + 0.787f * sat, 0.715f - 0.715f * sat, 0.072f - 0.072f * sat,
                 0.213f - 0.213f * sat, 0.715f + 0.285f * sat, 0.072f - 0.072f * sat,
                 0.213f - 0.213f * sat, 0.715f - 0.715f * sat, 0.072f + 0.928f * sat };
  for (int r = 0; r < 3; r++)             // erst Farbton, dann Sättigung: M = A · H
    for (int k = 0; k < 3; k++)
      uiM[r * 3 + k] = a[r * 3] * h[k] + a[r * 3 + 1] * h[3 + k] + a[r * 3 + 2] * h[6 + k];
}
static inline uint8_t uiClamp8(float v) { return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)(v + 0.5f); }
static inline uint32_t uiCol(uint32_t rgb) {          // Menüfarbe durch das Design-Filter schicken
  float r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
  return ((uint32_t)uiClamp8(uiM[0] * r + uiM[1] * g + uiM[2] * b) << 16) |
         ((uint32_t)uiClamp8(uiM[3] * r + uiM[4] * g + uiM[5] * b) << 8) |
          (uint32_t)uiClamp8(uiM[6] * r + uiM[7] * g + uiM[8] * b);
}
static inline uint16_t uiRgb565(uint32_t rgb) {
  return (uint16_t)(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
}

// ---- Pixel mischen ----
static inline void uiBlend(UiFb& f, int x, int y, uint32_t rgb, uint32_t a) {   // a: 0..255
  if ((unsigned)x >= UI_W || (unsigned)y >= UI_H) return;
  a = (a * f.amul + 127) / 255;
  if (!a) return;
  uint16_t d = f.p[y * UI_W + x];
  int dr = ((d >> 8) & 0xF8) | (d >> 13), dg = ((d >> 3) & 0xFC) | ((d >> 9) & 3), db = ((d << 3) & 0xF8) | ((d >> 2) & 7);
  int sr = (rgb >> 16) & 255, sg = (rgb >> 8) & 255, sb = rgb & 255;
  dr += ((sr - dr) * (int)a) / 255; dg += ((sg - dg) * (int)a) / 255; db += ((sb - db) * (int)a) / 255;
  f.p[y * UI_W + x] = (uint16_t)(((dr & 0xF8) << 8) | ((dg & 0xFC) << 3) | (db >> 3));
}
static inline uint32_t uiCov(float c) { return c <= 0 ? 0 : c >= 1 ? 255 : (uint32_t)(c * 255 + 0.5f); }

// ---- Hintergrund: radialer Verlauf #1d0f05 -> schwarz (wie das CSS des Menüs) ----
static uint16_t* uiBgBuf = nullptr;
static inline void uiMakeBackdrop() {
  if (!uiBgBuf) uiBgBuf = (uint16_t*)UI_ALLOC(UI_W * UI_H * 2);
  if (!uiBgBuf) return;
  uint32_t c0 = uiCol(0x1d0f05);
  float R = sqrtf(120.0f * 120.0f + 132.0f * 132.0f) * 0.72f;
  for (int y = 0; y < UI_H; y++)
    for (int x = 0; x < UI_W; x++) {
      float d = sqrtf((x + 0.5f - 120) * (x + 0.5f - 120) + (y + 0.5f - 108) * (y + 0.5f - 108)) / R;
      float t = d >= 1 ? 0 : 1 - d;
      uiBgBuf[y * UI_W + x] = uiRgb565(((uint32_t)uiClamp8(((c0 >> 16) & 255) * t) << 16) |
                                       ((uint32_t)uiClamp8(((c0 >> 8) & 255) * t) << 8) | uiClamp8((c0 & 255) * t));
    }
}
static inline void uiBackdrop(UiFb& f) {
  if (uiBgBuf) memcpy(f.p, uiBgBuf, UI_W * UI_H * 2); else memset(f.p, 0, UI_W * UI_H * 2);
}

// ---- Formen (weich) ----
static inline void uiDisc(UiFb& f, float cx, float cy, float r, uint32_t rgb, uint32_t a = 255) {
  int x0 = (int)floorf(cx - r - 1), x1 = (int)ceilf(cx + r + 1), y0 = (int)floorf(cy - r - 1), y1 = (int)ceilf(cy + r + 1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      uint32_t c = uiCov(r + 0.5f - sqrtf(dx * dx + dy * dy));
      if (c) uiBlend(f, x, y, rgb, a * c / 255);
    }
}
static inline void uiRing(UiFb& f, float cx, float cy, float r, float w, uint32_t rgb, uint32_t a = 255) {
  int R = (int)ceilf(r + w);
  for (int y = (int)cy - R; y <= (int)cy + R; y++)
    for (int x = (int)cx - R; x <= (int)cx + R; x++) {
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      uint32_t c = uiCov(w * 0.5f + 0.5f - fabsf(sqrtf(dx * dx + dy * dy) - r));
      if (c) uiBlend(f, x, y, rgb, a * c / 255);
    }
}
// Winkel und Abstand je Bildpunkt um die Mitte (120,120): einmal berechnet und gemerkt, denn der Ring bleibt beim Ziehen
// des Anfassers derselbe (atan2 und Wurzel je Bildpunkt waren der größte Posten beim Zeichnen).
struct UiPolar { uint16_t ang, dist; };            // ang: 0..65534 = 0..360°, dist: Abstand * 64; dist 0 = noch nicht berechnet
static UiPolar* uiPolar = nullptr;
static inline const UiPolar& uiPolarAt(int x, int y) {
  UiPolar& q = uiPolar[y * UI_W + x];
  if (!q.dist) {
    float dx = x + 0.5f - 120, dy = y + 0.5f - 120;
    float t = atan2f(dy, dx) * 57.29578f; if (t < 0) t += 360;
    uint32_t an = (uint32_t)(t * 182.04444f + 0.5f); if (an > 65534) an = 65534;
    uint32_t di = (uint32_t)(sqrtf(dx * dx + dy * dy) * 64 + 0.5f); if (di > 65535) di = 65535; if (!di) di = 1;
    q.ang = (uint16_t)an; q.dist = (uint16_t)di;
  }
  return q;
}
// Bogen (Winkel in Grad, 0 = rechts, im Uhrzeigersinn), mit runden Enden. Es werden nur die Zeilenabschnitte um den Ring
// besucht (nicht das ganze Quadrat), das Ergebnis ist dasselbe.
static inline void uiArc(UiFb& f, float cx, float cy, float r, float w, float startDeg, float sweepDeg,
                         uint32_t rgb, uint32_t a = 255) {
  if (sweepDeg <= 0) return;
  float st = fmodf(startDeg, 360.0f); if (st < 0) st += 360;
  float hw = w * 0.5f;
  float ax = cx + r * cosf(st * 0.01745329f), ay = cy + r * sinf(st * 0.01745329f);
  float en = (st + sweepDeg) * 0.01745329f;
  float bx = cx + r * cosf(en), by = cy + r * sinf(en);
  bool pol = (cx == 120.0f && cy == 120.0f);
  if (pol && !uiPolar) { uiPolar = (UiPolar*)UI_ALLOC(UI_W * UI_H * sizeof(UiPolar)); if (uiPolar) memset(uiPolar, 0, UI_W * UI_H * sizeof(UiPolar)); }
  pol = pol && uiPolar != nullptr;
  float ro = r + hw + 1.0f, ri = r - hw - 1.0f;
  int ya = (int)floorf(cy - ro), yb = (int)ceilf(cy + ro);
  if (ya < 0) ya = 0; if (yb > UI_H - 1) yb = UI_H - 1;
  for (int y = ya; y <= yb; y++) {
    float dyc = y + 0.5f - cy;
    float ox2 = ro * ro - dyc * dyc; if (ox2 < 0) continue;
    float ox = sqrtf(ox2);
    int xa = (int)floorf(cx - ox) - 1, xb = (int)ceilf(cx + ox) + 1;
    if (xa < 0) xa = 0; if (xb > UI_W - 1) xb = UI_W - 1;
    int hl = xb + 1, hr = xb + 1;                         // Loch innen: x in (hl, hr) wird übersprungen
    if (ri > 0 && dyc * dyc < ri * ri) {
      float ix = sqrtf(ri * ri - dyc * dyc);
      int l = (int)ceilf(cx - ix) + 1, rr = (int)floorf(cx + ix) - 1;
      if (rr - l >= 2) { hl = l; hr = rr; }
    }
    for (int x = xa; x <= xb; x++) {
      if (x > hl && x < hr) { x = hr - 1; continue; }
      float dx = x + 0.5f - cx, d, th = -1;
      if (pol) { const UiPolar& q = uiPolarAt(x, y); d = q.dist * (1.0f / 64.0f); th = q.ang * (360.0f / 65536.0f); }
      else d = sqrtf(dx * dx + dyc * dyc);
      if (fabsf(d - r) > hw + 1.0f) continue;                 // weit weg vom Ring: nichts zu tun
      float rad = hw + 0.5f - fabsf(d - r);
      float c = 0;
      if (rad > 0) {
        if (th < 0) { th = atan2f(dyc, dx) * 57.29578f; if (th < 0) th += 360; }
        float rel = th - st; if (rel < 0) rel += 360;
        if (rel <= sweepDeg) c = rad;
      }
      float da = 1e9f, db = 1e9f;                             // Rundung der Enden: nur nahe an den Endpunkten rechnen
      float xa2 = x + 0.5f - ax, ya2 = y + 0.5f - ay, xb2 = x + 0.5f - bx, yb2 = y + 0.5f - by;
      if (fabsf(xa2) < hw + 1.0f && fabsf(ya2) < hw + 1.0f) da = sqrtf(xa2 * xa2 + ya2 * ya2);
      if (fabsf(xb2) < hw + 1.0f && fabsf(yb2) < hw + 1.0f) db = sqrtf(xb2 * xb2 + yb2 * yb2);
      float cap = hw + 0.5f - (da < db ? da : db);
      if (cap > c) c = cap;
      uint32_t cv = uiCov(c);
      if (cv) uiBlend(f, x, y, rgb, a * cv / 255);
    }
  }
}
// Abgerundetes Rechteck mit Füllung und Rand (Rand innen, wie im CSS)
static inline void uiRRect(UiFb& f, float x, float y, float w, float h, float r,
                           uint32_t fillRgb, uint32_t fillA, uint32_t lineRgb, uint32_t lineA, float lw, float clipX = 1e9f) {
  float hx = w * 0.5f, hy = h * 0.5f, cx = x + hx, cy = y + hy;
  if (r > hy) r = hy; if (r > hx) r = hx;
  for (int py = (int)floorf(y) - 1; py <= (int)ceilf(y + h) + 1; py++)
    for (int px = (int)floorf(x) - 1; px <= (int)ceilf(x + w) + 1; px++) {
      float qx = fabsf(px + 0.5f - cx) - (hx - r), qy = fabsf(py + 0.5f - cy) - (hy - r);
      float mx = qx > 0 ? qx : 0, my = qy > 0 ? qy : 0;
      float d = sqrtf(mx * mx + my * my) + (qx > qy ? (qx < 0 ? qx : 0) : (qy < 0 ? qy : 0)) - r;   // Abstand zum Rand, innen negativ
      uint32_t cin = uiCov(0.5f - d);
      if (!cin) continue;
      if (fillA) {
        uint32_t cc = clipX > 1e8f ? 255 : uiCov(clipX - px);      // Füllung nur links von clipX (Fortschrittsbalken)
        if (cc) uiBlend(f, px, py, fillRgb, fillA * cin / 255 * cc / 255);
      }
      if (lineA && lw > 0) {
        uint32_t cl = uiCov(0.5f + d + lw);
        if (cl) uiBlend(f, px, py, lineRgb, lineA * cin / 255 * cl / 255);
      }
    }
}
static inline void uiRect(UiFb& f, int x, int y, int w, int h, uint32_t rgb, uint32_t a = 255) {
  for (int yy = y; yy < y + h; yy++) for (int xx = x; xx < x + w; xx++) uiBlend(f, xx, yy, rgb, a);
}

// ---- Schrift ----
static inline const UiGlyph* uiFindGlyph(const UiFont& ft, uint32_t cp) {
  int lo = 0, hi = ft.n - 1;
  while (lo <= hi) {                                    // Tabelle ist nach Codepunkt sortiert? Nein: ASCII zuerst, dann Rest -> linear für den Rest
    int mid = (lo + hi) / 2; uint32_t c = ft.g[mid].cp;
    if (c == cp) return &ft.g[mid];
    if (c < cp) lo = mid + 1; else hi = mid - 1;
  }
  for (int i = 0; i < ft.n; i++) if (ft.g[i].cp == cp) return &ft.g[i];
  return nullptr;
}
static inline uint32_t uiNextCp(const char*& s) {       // UTF-8 -> Codepunkt
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) { uint32_t r = ((c & 0x1F) << 6) | ((uint8_t)*s++ & 0x3F); return r; }
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) { uint32_t r = ((c & 0x0F) << 12) | (((uint8_t)s[0] & 0x3F) << 6) | ((uint8_t)s[1] & 0x3F); s += 2; return r; }
  return '?';
}
static inline float uiTextW(const UiFont& ft, const char* s, float px) {
  float sc = px / 64.0f, w = 0;
  while (*s) {
    uint32_t cp = uiNextCp(s);
    const UiGlyph* g = uiFindGlyph(ft, cp); if (!g) g = uiFindGlyph(ft, '?');
    if (g) w += g->adv16 / 16.0f * sc;
  }
  return w;
}
// Deckkraft einer skalierten Glyphe an Bildpunkt (dx,dy): Flächenmittel über die Quellpixel
static inline float uiGlyphCov(const UiFont& ft, const UiGlyph& g, float gx0, float gy0, float inv, int dx, int dy) {
  float sx0 = (dx - gx0) * inv, sx1 = (dx + 1 - gx0) * inv, sy0 = (dy - gy0) * inv, sy1 = (dy + 1 - gy0) * inv;
  if (sx1 <= 0 || sy1 <= 0 || sx0 >= g.w || sy0 >= g.h) return 0;
  if (sx0 < 0) sx0 = 0; if (sy0 < 0) sy0 = 0; if (sx1 > g.w) sx1 = g.w; if (sy1 > g.h) sy1 = g.h;
  const uint8_t* b = ft.bits + g.off;
  float sum = 0, area = 0;
  for (int iy = (int)sy0; iy < (int)ceilf(sy1); iy++) {
    float wy = (iy + 1 < sy1 ? iy + 1 : sy1) - (iy > sy0 ? iy : sy0);
    for (int ix = (int)sx0; ix < (int)ceilf(sx1); ix++) {
      float wx = (ix + 1 < sx1 ? ix + 1 : sx1) - (ix > sx0 ? ix : sx0);
      sum += b[iy * g.w + ix] * wx * wy; area += wx * wy;
    }
  }
  (void)area;
  float c = sum / (255.0f * inv * inv);                 // ein Bildpunkt deckt inv*inv Quellpixel ab; außerhalb der Glyphe ist es leer
  return c > 1 ? 1 : c;
}

#define UI_TMP_W UI_W
#define UI_TMP_H 120
static uint8_t* uiTmp = nullptr;          // Maske für Schein (Glow)

enum { UI_LEFT = 0, UI_CENTER = 1 };
// Zeichnet eine Zeile. top = Oberkante der Zeilenbox (CSS top), px = Schriftgröße, lh = Zeilenhöhe als Vielfaches.
// glowA > 0: weicher Schein in glowRgb (wie text-shadow 0 0 3cqw), Radius glowR Pixel.
static inline float uiBaseline(const UiFont& ft, float top, float px, float lh) {
  float sc = px / 64.0f;
  return top + (lh * px - (ft.asc + ft.desc) * sc) * 0.5f + ft.asc * sc;
}
static inline void uiTextBase(UiFb& f, const UiFont& ft, const char* s, float cx, float baseline, float px, uint32_t rgb,
                          uint32_t a = 255, uint32_t glowRgb = 0, uint32_t glowA = 0, float glowR = 0,
                          int align = UI_CENTER) {
  float sc = px / 64.0f, inv = 1.0f / sc;
  float tw = uiTextW(ft, s, px);
  float pen = align == UI_CENTER ? cx - tw * 0.5f : cx;
  // Zwei Durchläufe: erst Schein, dann Text
  for (int pass = (glowA && glowR > 0.5f) ? 0 : 1; pass < 2; pass++) {
    float x = pen;
    if (pass == 0) {
      if (!uiTmp) uiTmp = (uint8_t*)UI_ALLOC(UI_TMP_W * UI_TMP_H);
      if (!uiTmp) continue;
      int bandTop = (int)floorf(baseline - ft.asc * sc - glowR * 2), bandH = (int)ceilf((ft.asc + ft.desc) * sc + glowR * 4);
      if (bandH > UI_TMP_H) bandH = UI_TMP_H;
      int r = (int)(glowR * 0.55f + 0.5f); if (r < 1) r = 1;
      // Nur die Spalten um den Text herum (Textbreite plus Weichzeichner-Reichweite 2r plus Überhang der Zeichen) bearbeiten:
      // weiter außen ist die Maske ohnehin leer, das Ergebnis bleibt gleich, kostet aber einen Bruchteil.
      int xl = (int)floorf(pen) - 2 * r - 8, xr = (int)ceilf(pen + tw) + 2 * r + 8;
      if (xl < 0) xl = 0; if (xr > UI_TMP_W) xr = UI_TMP_W;
      if (xr <= xl) continue;
      for (int y = 0; y < bandH; y++) memset(uiTmp + y * UI_TMP_W + xl, 0, xr - xl);
      const char* p = s; float gxp = pen;
      while (*p) {
        uint32_t cp = uiNextCp(p);
        const UiGlyph* g = uiFindGlyph(ft, cp); if (!g) g = uiFindGlyph(ft, '?');
        if (!g) continue;
        if (g->w) {
          float gx0 = gxp + g->xo * sc, gy0 = baseline + g->yo * sc;
          for (int dy = (int)floorf(gy0); dy < (int)ceilf(gy0 + g->h * sc); dy++)
            for (int dx = (int)floorf(gx0); dx < (int)ceilf(gx0 + g->w * sc); dx++) {
              int ty = dy - bandTop; if (ty < 0 || ty >= bandH || dx < xl || dx >= xr) continue;
              float c = uiGlyphCov(ft, *g, gx0, gy0, inv, dx, dy);
              if (c > 0) { int v = (int)(c * 255 + 0.5f) + uiTmp[ty * UI_TMP_W + dx]; uiTmp[ty * UI_TMP_W + dx] = v > 255 ? 255 : v; }
            }
        }
        gxp += g->adv16 / 16.0f * sc;
      }
      // Weichzeichnen: zwei Durchläufe mit Kastenfilter (nahe an Gauß)
      static uint16_t line[UI_TMP_W + 64];
      for (int it = 0; it < 2; it++) {
        for (int y = 0; y < bandH; y++) {                         // waagerecht
          uint8_t* row = uiTmp + y * UI_TMP_W; int acc = 0;
          for (int x2 = xl - r; x2 <= xl + r; x2++) if (x2 >= xl && x2 < xr) acc += row[x2];
          for (int x2 = xl; x2 < xr; x2++) {
            line[x2] = acc / (2 * r + 1);
            int add = x2 + r + 1, sub = x2 - r;
            if (add < xr) acc += row[add];
            if (sub >= xl) acc -= row[sub];
          }
          for (int x2 = xl; x2 < xr; x2++) row[x2] = (uint8_t)line[x2];
        }
        for (int x2 = xl; x2 < xr; x2++) {                        // senkrecht
          int acc = 0;
          for (int y2 = -r; y2 <= r; y2++) if (y2 >= 0 && y2 < bandH) acc += uiTmp[y2 * UI_TMP_W + x2];
          for (int y2 = 0; y2 < bandH; y2++) {
            line[y2] = acc / (2 * r + 1);
            int add = y2 + r + 1, sub = y2 - r;
            if (add < bandH) acc += uiTmp[add * UI_TMP_W + x2];
            if (sub >= 0) acc -= uiTmp[sub * UI_TMP_W + x2];
          }
          for (int y2 = 0; y2 < bandH; y2++) uiTmp[y2 * UI_TMP_W + x2] = (uint8_t)line[y2];
        }
      }
      for (int y = 0; y < bandH; y++)
        for (int x2 = xl; x2 < xr; x2++) {
          uint32_t m = uiTmp[y * UI_TMP_W + x2];
          if (m) uiBlend(f, x2, bandTop + y, glowRgb, glowA * m / 255);
        }
    } else {
      const char* p = s;
      while (*p) {
        uint32_t cp = uiNextCp(p);
        const UiGlyph* g = uiFindGlyph(ft, cp); if (!g) g = uiFindGlyph(ft, '?');
        if (!g) continue;
        if (g->w) {
          float gx0 = x + g->xo * sc, gy0 = baseline + g->yo * sc;
          for (int dy = (int)floorf(gy0); dy < (int)ceilf(gy0 + g->h * sc); dy++)
            for (int dx = (int)floorf(gx0); dx < (int)ceilf(gx0 + g->w * sc); dx++) {
              float c = uiGlyphCov(ft, *g, gx0, gy0, inv, dx, dy);
              if (c > 0.004f) uiBlend(f, dx, dy, rgb, uiCov(c) * a / 255);
            }
        }
        x += g->adv16 / 16.0f * sc;
      }
    }
  }
}

static inline void uiText(UiFb& f, const UiFont& ft, const char* s, float cx, float top, float px, uint32_t rgb,
                          uint32_t a = 255, float lh = 1.0f, uint32_t glowRgb = 0, uint32_t glowA = 0, float glowR = 0,
                          int align = UI_CENTER) {
  uiTextBase(f, ft, s, cx, uiBaseline(ft, top, px, lh), px, rgb, a, glowRgb, glowA, glowR, align);
}
// Gesamte Anzeige abdunkeln (Nachbarn: Deckkraft .7 bzw. .5 über Schwarz)
static inline void uiDim(UiFb& f, uint32_t k256) {
  for (int i = 0; i < UI_W * UI_H; i++) {
    uint16_t d = f.p[i];
    uint32_t r = ((d >> 11) & 31) * k256 >> 8, g = ((d >> 5) & 63) * k256 >> 8, b = (d & 31) * k256 >> 8;
    f.p[i] = (uint16_t)((r << 11) | (g << 5) | b);
  }
}
