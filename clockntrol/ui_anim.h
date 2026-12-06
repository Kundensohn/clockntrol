// ============================================================
//  ui_anim.h – Bildmischung für die Wisch-Animation (reine Rechenroutinen, ohne Hardware)
//
//  Waagerecht: die fünf Displays zeigen zusammen ein Band aus Karten (Räume bzw. Geräte), das sich
//  mit dem Finger verschiebt. Jedes Display zeigt den Ausschnitt "Karte A ab Spalte sh, rechts davon
//  Karte B". Die Deckkraft der Karten hängt vom Abstand zur Mitte ab (1,0 / 0,7 / 0,5) und läuft
//  beim Schieben stufenlos mit.
//  Senkrecht (nur als Ersatz, wenn der Hardware-Scroll des Displaycontrollers nicht genutzt wird):
//  k Zeilen der neuen Ansicht schieben die alte aus dem Bild.
// ============================================================
#pragma once
#include "ui_gfx.h"

// RGB565-Pixel mit a32/32 multiplizieren (a32 = 0..32)
static inline uint16_t uiMul565(uint16_t p, uint32_t a32) {
  uint32_t v = (p | ((uint32_t)p << 16)) & 0x07E0F81Fu;
  v = (v * a32) >> 5;
  v &= 0x07E0F81Fu;
  return (uint16_t)(v | (v >> 16));
}

// Deckkraft (0..32) einer Karte nach Abstand zur Mitte in Kartenbreiten
static inline uint32_t uiDimA32(float d) {
  if (d < 0) d = -d;
  float a = d <= 1 ? 1.0f - 0.3f * d : (d <= 2 ? 0.7f - 0.2f * (d - 1) : 0.5f);
  return (uint32_t)(a * 32 + 0.5f);
}

// n Pixel kopieren, dabei abdunkeln; src == nullptr ergibt Schwarz
static inline void uiRowScale(uint16_t* dst, const uint16_t* src, int n, uint32_t a32) {
  if (n <= 0) return;
  if (!src) { memset(dst, 0, (size_t)n * 2); return; }
  if (a32 >= 32) { memcpy(dst, src, (size_t)n * 2); return; }
  for (int x = 0; x < n; x++) dst[x] = uiMul565(src[x], a32);
}

// Waagerechter Ausschnitt: links Karte A ab Spalte sh (Breite 240-sh), rechts Karte B ab Spalte 0 (Breite sh)
static void uiCompStrip(uint16_t* out, const uint16_t* A, uint32_t aA, const uint16_t* B, uint32_t aB, int sh) {
  if (sh < 0) sh = 0;
  if (sh > UI_W) sh = UI_W;
  int wA = UI_W - sh;
  for (int y = 0; y < UI_H; y++) {
    uint16_t* d = out + y * UI_W;
    if (wA > 0) uiRowScale(d, A ? A + y * UI_W + sh : nullptr, wA, aA);
    if (sh > 0) uiRowScale(d + wA, B ? B + y * UI_W : nullptr, sh, aB);
  }
}

// Senkrechter Ausschnitt (Ersatz für den Hardware-Scroll). O = alte Ansicht (fertig abgedunkelt), T = neue Ansicht mit
// Deckkraft aT (nullptr = schwarz). dir < 0: Inhalt wandert nach oben, die neue Ansicht kommt unten herein;
// dir > 0: Inhalt wandert nach unten, die neue kommt oben herein. k = Zeilen von T im Bild.
static void uiCompVert(uint16_t* out, const uint16_t* O, const uint16_t* T, uint32_t aT, int k, int dir) {
  if (k < 0) k = 0;
  if (k > UI_H) k = UI_H;
  for (int y = 0; y < UI_H; y++) {
    uint16_t* d = out + y * UI_W;
    if (dir < 0) {
      if (y < UI_H - k) memcpy(d, O + (y + k) * UI_W, UI_W * 2);
      else uiRowScale(d, T ? T + (y - (UI_H - k)) * UI_W : nullptr, UI_W, aT);
    } else {
      if (y < k) uiRowScale(d, T ? T + (UI_H - k + y) * UI_W : nullptr, UI_W, aT);
      else memcpy(d, O + (y - k) * UI_W, UI_W * 2);
    }
  }
}
