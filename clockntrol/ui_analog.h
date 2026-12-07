// ============================================================
//  ui_analog.h – Zeiger der Analoguhr (Zifferblatt kommt als Bild aus dem Designer)
//
//  Zeichnet Stunden-, Minuten- und Sekundenzeiger, Unterzifferblatt-Zeiger, Datum und Nabe nach dem Vorbild von hands()
//  im Designer (design_page.html) in einen 240x240-Bildspeicher (RGB565). Schein (Glow) wird mit drei breiteren,
//  schwächeren Durchgängen angenähert. Braucht nur ui_gfx.h, läuft auch am PC.
// ============================================================
#pragma once
#include "ui_gfx.h"
#include <math.h>

struct AnParams {
  float hl = 40, hw = 7, ml = 62, mw = 5;          // Länge in % des Radius, Breite in Pixeln
  float glowSize = 16, glowStr = 75;
  bool sec = true, secd = false, print = false;
  char hstyle = 'l';                               // l = Linie, b = Baton, s = Schwert
  uint8_t dsub = 0;                                // 0 keins, 1 = drei kleine Zifferblätter (tri), 2 = nur Zeiger (hands)
  uint8_t ddate = 0;                               // 0 keins, 3 = rechts, 6 = unten
  uint32_t core = 0xffc880, glow = 0xff6a10, secc = 0xff4d2e;
};

// Strecke von (x0,y0) nach (x1,y1), Breite w0 am Anfang bis w1 am Ende; rund oder gerade abgeschnitten
static inline void anSeg(UiFb& f, float x0, float y0, float x1, float y1, float w0, float w1, bool round, uint32_t rgb, uint32_t a) {
  if (a == 0) return;
  float dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
  if (len2 < 1e-6f) return;
  float len = sqrtf(len2), inv = 1.0f / len2;
  float wm = w0 > w1 ? w0 : w1, pad = wm * 0.5f + 1.5f;
  int xa = (int)floorf((x0 < x1 ? x0 : x1) - pad), xb = (int)ceilf((x0 > x1 ? x0 : x1) + pad);
  int ya = (int)floorf((y0 < y1 ? y0 : y1) - pad), yb = (int)ceilf((y0 > y1 ? y0 : y1) + pad);
  if (xa < 0) xa = 0;
  if (ya < 0) ya = 0;
  if (xb > UI_W - 1) xb = UI_W - 1;
  if (yb > UI_H - 1) yb = UI_H - 1;
  for (int y = ya; y <= yb; y++) {
    float py = y + 0.5f - y0;
    for (int x = xa; x <= xb; x++) {
      float px = x + 0.5f - x0;
      float t = (px * dx + py * dy) * inv;
      float tc = t < 0 ? 0 : t > 1 ? 1 : t;
      float r = (w0 + (w1 - w0) * tc) * 0.5f, d;
      if (round) { float qx = px - dx * tc, qy = py - dy * tc; d = sqrtf(qx * qx + qy * qy); }
      else {
        float perp = fabsf(px * dy - py * dx) / len;
        float over = t < 0 ? -t * len : t > 1 ? (t - 1) * len : 0;
        d = perp > over ? perp : over;
        // Breite entlang der Strecke (verjüngt) gilt auch für den senkrechten Abstand
      }
      float cov = r - d + 0.5f;
      if (cov <= 0) continue;
      uiBlend(f, x, y, rgb, a * uiCov(cov) / 255);
    }
  }
}

// Ein Zeiger (Winkel ang im Bogenmaß, 0 = oben, im Uhrzeigersinn). pass(zusatzBreite, farbe, deckkraft) zeichnet einen Durchgang.
template <class F> static inline void anHandPasses(F&& pass, const AnParams& P, bool hasCol, uint32_t col) {
  if (hasCol) {
    if (!P.print) pass(P.glowSize * 0.6f, col, 90, false);
    pass(0, col, 255, false);
  } else if (P.print) {
    pass(0, P.core, 255, false);
  } else {
    float gs = P.glowStr / 100.0f;
    pass(P.glowSize * 0.9f, P.glow, (uint32_t)(255 * 0.16f * gs), false);
    pass(P.glowSize * 0.5f, P.glow, (uint32_t)(255 * 0.28f * gs), false);
    pass(P.glowSize * 0.18f, P.glow, (uint32_t)(255 * 0.7f * gs > 255 ? 255 : 255 * 0.7f * gs), false);
    pass(0, P.core, 255, true);                      // Kern, schmaler
  }
}

static inline void anShape(UiFb& f, const AnParams& P, float ang, float len, float tail, float lw, bool hasCol, uint32_t col) {
  const float c = 120.0f;
  float ca = sinf(ang), sa = -cosf(ang);
  anHandPasses([&](float add, uint32_t rgb, uint32_t a, bool core) {
    if (P.hstyle == 's') {
      float bw = lw * 0.62f;
      float wb = core ? bw * 0.45f : bw, wm = (core ? bw * 0.45f : bw) * 2;
      float add2 = core ? 0 : add;
      float m0x = c + ca * len * 0.22f, m0y = c + sa * len * 0.22f;
      anSeg(f, c - ca * tail, c - sa * tail, m0x, m0y, wb + add2 + 0.5f, wm + add2 + 0.5f, false, rgb, a);
      anSeg(f, m0x, m0y, c + ca * len, c + sa * len, wm + add2 + 0.5f, 0.5f + add2 * 0.5f, false, rgb, a);
    } else {
      bool baton = P.hstyle == 'b';
      float wl = baton ? lw * 1.1f : lw;
      if (core) { wl = wl * 0.45f; if (wl < 1) wl = 1; }
      else wl += add;
      anSeg(f, c - ca * tail, c - sa * tail, c + ca * len, c + sa * len, wl, wl, !baton, rgb, a);
    }
  }, P, hasCol, col);
}

// kurzer Zeiger im Unterzifferblatt
static inline void anSubHand(UiFb& f, const AnParams& P, float cx, float cy, float ang, float l) {
  float x1 = cx + sinf(ang) * l, y1 = cy - cosf(ang) * l;
  anHandPasses([&](float add, uint32_t rgb, uint32_t a, bool core) {
    float w = core ? 1.0f : 1.6f + add;
    anSeg(f, cx, cy, x1, y1, w, w, true, rgb, a);
  }, P, false, 0);
}

// Zeiger, Datum, Nabe für die Uhrzeit h (0..23), m, s und den Tag des Monats
static inline void anDrawHands(UiFb& f, const AnParams& P, int h, int m, int s, int day) {
  const float R = 120.0f, PI_ = 3.14159265f;
  h %= 12;
  if (P.ddate) {
    float dx = P.ddate == 3 ? 120 + R * 0.62f : 120, dy = P.ddate == 3 ? 120 : 120 + R * 0.52f;
    char buf[4]; snprintf(buf, sizeof buf, "%d", day);
    float px = R * 0.15f * 1.35f;
    uiText(f, UI_FONT_REG, buf, dx, dy - px * 0.58f, px, P.print ? P.core : P.glow, 255, 1.0f);
  }
  if (P.dsub) {
    static const float sp[3][2] = { {0.45f, 0}, {0, 0.45f}, {-0.45f, 0} };
    float a0 = s * 6.0f, a1 = (m % 30) * 12.0f + s / 5.0f, a2 = (h + m / 60.0f) * 30.0f;
    anSubHand(f, P, 120 + sp[2][0] * R, 120 + sp[2][1] * R, a0 * PI_ / 180, R * 0.16f);
    anSubHand(f, P, 120 + sp[0][0] * R, 120 + sp[0][1] * R, a1 * PI_ / 180, R * 0.16f);
    anSubHand(f, P, 120 + sp[1][0] * R, 120 + sp[1][1] * R, a2 * PI_ / 180, R * 0.16f);
  }
  anShape(f, P, (h + m / 60.0f) * PI_ / 6, R * P.hl / 100, 8, P.hw, false, 0);
  anShape(f, P, (m + s / 60.0f) * PI_ / 30, R * P.ml / 100, 10, P.mw, false, 0);
  if (P.sec) {
    anShape(f, P, s * PI_ / 30, R * 0.8f, 18, 1.8f, true, P.secc);
    if (P.secd) { float a = s * PI_ / 30; uiDisc(f, 120 + sinf(a) * R * 0.62f, 120 - cosf(a) * R * 0.62f, 5.5f, P.secc, 255); }
  }
  float hr = P.hw * 0.7f + 1;                       // Nabe
  if (!P.print) uiDisc(f, 120, 120, hr + P.glowSize * 0.22f, P.glow, (uint32_t)(255 * 0.2f * P.glowStr / 100));
  uiDisc(f, 120, 120, hr, P.core, 255);
}
