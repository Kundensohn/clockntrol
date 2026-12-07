// ============================================================
//  ui_tiles.h – Kacheln auf den äußeren Displays (Wetter, Einkaufsliste, Müll) und Entität
//  Gleiches Aussehen wie die virtuelle Uhr (/sim). Die Daten bereitet lcd_s3.h auf (aus dem JSON von widgets.h).
//  Braucht ui_screens.h und ui_analog.h (Strecke mit runden Enden für die Symbole).
// ============================================================
#pragma once
#include "ui_screens.h"
#include "ui_analog.h"

struct TileWx {
  bool ok = false, have = false;
  char cond[24] = "";
  char txt[24] = "";                          // Wetterlage als Text
  char temp[10] = "";                         // z. B. "12°" oder "-3°"
  int nfc = 0;
  struct { char day[6]; char val[16]; } fc[3];
};
struct TileTodo { bool ok = false, have = false; int n = 0; char items[4][40]; int ni = 0; };
struct TileWaste {
  bool ok = false, have = false, empty = false, morgen = false;
  char when[24] = "";
  int nn = 0; char names[3][28]; uint32_t col[3];
  char next[48] = "";
};

// ---- Symbole (24x24-Raster wie in der virtuellen Uhr, Strichstärke 1,5) ----
struct TileIcon {
  UiFb& f; float ox, oy, k, w; uint32_t rgb;
  void seg(float x0, float y0, float x1, float y1) { anSeg(f, ox + x0 * k, oy + y0 * k, ox + x1 * k, oy + y1 * k, w, w, true, rgb, 255); }
  void arc(float cx, float cy, float r, float a0, float a1) {         // Winkel in Grad, 0 = rechts, y nach unten
    int n = (int)(fabsf(a1 - a0) / 8) + 2;
    float px = cx + r * cosf(a0 * 0.0174533f), py = cy + r * sinf(a0 * 0.0174533f);
    for (int i = 1; i <= n; i++) {
      float a = (a0 + (a1 - a0) * i / n) * 0.0174533f, x = cx + r * cosf(a), y = cy + r * sinf(a);
      seg(px, py, x, y); px = x; py = y;
    }
  }
  void cloud(float dy) {
    arc(7, 13.5f + dy, 4, 90, 265.7f); arc(11.69f, 11.56f + dy, 5.4f, 202.4f, 349.8f); arc(16.24f, 14.02f + dy, 3.5f, -77.5f, 84.1f);
    seg(16.6f, 17.5f + dy, 7, 17.5f + dy);
  }
  void dot(float x, float y, float r) { uiDisc(f, ox + x * k, oy + y * k, r * k, rgb, 255); }
};
static inline void uiWxIcon(UiFb& f, const char* c, float ox, float oy, float size) {
  TileIcon t{ f, ox, oy, size / 24.0f, 1.5f * size / 24.0f, uiCol(UI_C_MAIN) };
  auto is = [&](const char* s) { return strcmp(c, s) == 0; };
  if (is("sunny")) {
    t.arc(12, 12, 4.2f, 0, 360);
    static const float r[8][4] = { {12, 2.6f, 12, 5.2f}, {12, 18.8f, 12, 21.4f}, {2.6f, 12, 5.2f, 12}, {18.8f, 12, 21.4f, 12}, {5.4f, 5.4f, 7.3f, 7.3f}, {16.7f, 16.7f, 18.6f, 18.6f}, {18.6f, 5.4f, 16.7f, 7.3f}, {7.3f, 16.7f, 5.4f, 18.6f} };
    for (auto& s : r) t.seg(s[0], s[1], s[2], s[3]);
  } else if (is("clear-night")) {
    t.arc(17.24f, 6.76f, 8, 72.8f, 197.2f);          // Mondsichel: innere Kante, dann äußerer Kreis
    t.arc(11.96f, 12.04f, 8, 252.9f, 17.1f);
  } else if (is("partlycloudy")) {
    t.arc(8.2f, 8.2f, 2.9f, 0, 360);
    t.seg(8.2f, 2.4f, 8.2f, 3.8f); t.seg(2.4f, 8.2f, 3.8f, 8.2f); t.seg(4.1f, 4.1f, 5.1f, 5.1f); t.seg(12.3f, 4.1f, 11.3f, 5.1f);
    t.arc(8.6f, 15.4f, 3.6f, 90, 270); t.arc(13.3f, 13.2f, 4.8f, 206, 349); t.arc(15.8f, 15.4f, 3.1f, -80, 90); t.seg(17.5f, 19, 9, 19);
  } else if (is("rainy") || is("pouring") || is("snowy") || is("snowy-rainy") || is("hail") || is("lightning") || is("lightning-rainy")) {
    t.cloud(-2.5f);
    if (is("rainy")) { t.seg(8.5f, 18.5f, 7.5f, 21.1f); t.seg(12.5f, 18.5f, 11.5f, 21.1f); t.seg(16.5f, 18.5f, 15.5f, 21.1f); }
    else if (is("pouring")) { t.seg(8, 17.5f, 6.7f, 21.1f); t.seg(12, 17.5f, 10.7f, 21.1f); t.seg(16, 17.5f, 14.7f, 21.1f); }
    else if (is("snowy")) { t.dot(8.5f, 19, 0.7f); t.dot(12.5f, 20.4f, 0.7f); t.dot(16.5f, 19, 0.7f); }
    else if (is("snowy-rainy")) { t.seg(9, 18.5f, 8, 21.1f); t.dot(14.5f, 19.8f, 0.7f); }
    else if (is("hail")) { t.dot(8.5f, 19.2f, 0.9f); t.dot(12.5f, 20.6f, 0.9f); t.dot(16.5f, 19.2f, 0.9f); }
    else { t.seg(12.8f, 14.8f, 10.2f, 18.4f); t.seg(10.2f, 18.4f, 13.2f, 18.4f); t.seg(13.2f, 18.4f, 11.6f, 21.8f); }
  } else if (is("fog")) {
    t.seg(4, 8.5f, 20, 8.5f); t.seg(6, 12.5f, 18, 12.5f); t.seg(4, 16.5f, 20, 16.5f);
  } else if (is("windy") || is("windy-variant")) {
    t.seg(3, 9, 14, 9); t.arc(14, 6.5f, 2.5f, 90, -60); t.seg(3, 14, 18, 14); t.arc(18, 16.5f, 2.5f, -90, 120); t.seg(3, 19, 10, 19);
  } else if (is("exceptional")) {
    t.seg(12, 3.5f, 21.5f, 20); t.seg(21.5f, 20, 2.5f, 20); t.seg(2.5f, 20, 12, 3.5f); t.seg(12, 10, 12, 14.5f); t.dot(12, 17.3f, 0.5f);
  } else t.cloud(0);
}

// ---- gemeinsamer Titel ----
static inline void uiTileTitle(UiFb& f, const char* t, float topCqh = 12) {
  float px = uiFitPx(UI_FONT_REG, t, 8.5f * UI_CQ, 84 * UI_CQ);
  uiText(f, UI_FONT_REG, t, 120, topCqh * UI_CQ, px, uiCol(UI_C_TTL), 255, 1.1f);
}
static inline void uiTileBig(UiFb& f, const char* s, float topCqh, float cqw) {
  float px = uiFitPx(UI_FONT_LIGHT, s, cqw * UI_CQ, 80 * UI_CQ);
  float base = uiBaseline(UI_FONT_LIGHT, topCqh * UI_CQ, px, 1.0f);
  uiTextBase(f, UI_FONT_LIGHT, s, 120, base, px, uiCol(UI_C_BIG), 255, uiCol(0xff7814), (uint32_t)(0.65f * 255), 3 * UI_CQ);
}
static inline void uiTileNote(UiFb& f, const char* title, const char* s) {     // Titel und ein Wort (… / – / Hinweis)
  uiBackdrop(f);
  uiTileTitle(f, title);
  uiTileBig(f, s, 38, 14);
}

static inline void uiDrawWeather(UiFb& f, const TileWx& w, const char* title, const char* noEnt) {
  uiBackdrop(f);
  uiTileTitle(f, title);
  if (noEnt) { uiSubText(f, noEnt, 44, 8.5f); return; }
  if (!w.ok) { uiTileBig(f, w.have ? "-" : "...", 38, 22); return; }
  uiWxIcon(f, w.cond, 120 - 7.5f * UI_CQ, 21 * UI_CQ, 15 * UI_CQ);
  uiTileBig(f, w.temp, 36, 22);
  uiSubText(f, w.txt, 59, 8.5f);
  if (w.nfc > 0) {
    float px = 6.6f * UI_CQ, gap = 5 * UI_CQ, tot = 0, cw[3];
    for (int i = 0; i < w.nfc; i++) { float a = uiTextW(UI_FONT_REG, w.fc[i].day, px), b = uiTextW(UI_FONT_REG, w.fc[i].val, px); cw[i] = a > b ? a : b; tot += cw[i]; }
    tot += gap * (w.nfc - 1);
    float x = 120 - tot / 2, top = 72 * UI_CQ, lh = 1.2f;
    for (int i = 0; i < w.nfc; i++) {
      float cx = x + cw[i] / 2;
      uiText(f, UI_FONT_REG, w.fc[i].day, cx, top, px, uiCol(0xe89a55), 255, lh);
      uiText(f, UI_FONT_REG, w.fc[i].val, cx, top + px * lh, px, uiCol(UI_C_SUB), 255, lh);
      x += cw[i] + gap;
    }
  }
}

static inline void uiDrawTodo(UiFb& f, const TileTodo& t, const char* title, const char* noEnt) {
  uiBackdrop(f);
  uiTileTitle(f, title);
  if (noEnt) { uiSubText(f, noEnt, 44, 8.5f); return; }
  if (!t.ok) { uiTileBig(f, t.have ? "-" : "...", 38, 12); return; }
  if (!t.n) { uiTileBig(f, LT("Alles da", "All set"), 42, 12); return; }
  float px = 9 * UI_CQ, left = 0.17f * UI_W, maxW = 0.66f * UI_W;
  for (int i = 0; i < t.ni && i < 4; i++) {
    float top = (31 + i * 11.5f) * UI_CQ, fpx = uiFitPx(UI_FONT_REG, t.items[i], px, maxW - 8);
    uiDisc(f, left + 2.2f, top + px * 0.62f, 2.0f, uiCol(0xffc58a), 255);
    uiTextBase(f, UI_FONT_REG, t.items[i], left + 9, uiBaseline(UI_FONT_REG, top, fpx, 1.0f), fpx, uiCol(0xffc58a), 255, 0, 0, 0, UI_LEFT);
  }
  char s[24]; if (t.n == 1) snprintf(s, sizeof s, "%s", LT("1 Eintrag", "1 item")); else snprintf(s, sizeof s, LT("%d Einträge", "%d items"), t.n);
  uiSubText(f, s, 79, 7);
}

static inline void uiDrawWaste(UiFb& f, const TileWaste& w, const char* title, const char* noEnt) {
  uiBackdrop(f);
  uiTileTitle(f, title);
  if (noEnt) { uiSubText(f, noEnt, 44, 8.5f); return; }
  if (!w.ok) { uiTileBig(f, w.have ? "-" : "...", 38, 14.5f); return; }
  if (w.empty) { uiTileBig(f, LT("kein Termin", "no pickup"), 42, 12); return; }
  float shift = w.morgen ? 6 : 0;
  uiTileBig(f, w.when, 31, 14.5f);
  if (w.morgen) uiSubText(f, LT("Tonne rausstellen", "Put the bin out"), 49, 6.4f, 0xff9a3c);
  for (int i = 0; i < w.nn && i < 3; i++) {
    float px = 8.6f * UI_CQ, top = (52 + i * 11 + shift) * UI_CQ, tw = uiTextW(UI_FONT_REG, w.names[i], px), dot = 4 * UI_CQ, gap = 2.4f * UI_CQ;
    float x0 = 120 - (dot + gap + tw) / 2;
    float cy = top + px * 0.58f;
    uiDisc(f, x0 + dot / 2, cy, dot * 0.75f, w.col[i], 70);
    uiDisc(f, x0 + dot / 2, cy, dot / 2, w.col[i], 255);
    uiTextBase(f, UI_FONT_REG, w.names[i], x0 + dot + gap, uiBaseline(UI_FONT_REG, top, px, 1.0f), px, uiCol(0xffc58a), 255, 0, 0, 0, UI_LEFT);
  }
  if (w.next[0]) {
    float px = 6.4f * UI_CQ, top = (w.morgen ? 83 : 76) * UI_CQ;
    uiText(f, UI_FONT_REG, w.next, 120, top, uiFitPx(UI_FONT_REG, w.next, px, 60 * UI_CQ), uiCol(UI_C_FAINT), 255, 1.0f);
  }
}
