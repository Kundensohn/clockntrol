// ============================================================
//  ui_screens.h – Raum- und Geräteansichten für die runden Displays
//
//  Gleicher Aufbau und gleiche Farben wie die virtuelle Uhr (/sim):
//  Bogen, Titel, großer Wert, Zusatzzeile, Knöpfe und Punkte.
//  Maße stammen aus dem CSS der virtuellen Uhr (1 cqw = 2,4 px).
// ============================================================
#pragma once
#include "i18n.h"
#include <stdio.h>
#include "ui_gfx.h"

struct UiHit { int16_t x0, y0, x1, y1; char act[8]; };
struct UiHits {
  UiHit h[8]; int n = 0;
  void add(int x0, int y0, int x1, int y1, const char* a) {
    if (n >= 8) return;
    h[n].x0 = x0; h[n].y0 = y0; h[n].x1 = x1; h[n].y1 = y1;
    strncpy(h[n].act, a, 7); h[n].act[7] = 0; n++;
  }
  const char* find(int x, int y) const {
    for (int i = 0; i < n; i++) if (x >= h[i].x0 && x <= h[i].x1 && y >= h[i].y0 && y <= h[i].y1) return h[i].act;
    return nullptr;
  }
};

struct UiRoomFace { char floor[40], room[40], sub[56]; int nFloors, iFloor, nRooms, iRoom; };
struct UiDevFace {
  char title[48], big[24], small[8], sub[56], pill[16];
  bool wheel = false, wpick = false; float whue = 0, wsat = 0;   // Farbkreis über das ganze Display (Farbton, Sättigung 0..100, Markierung)
  char mlabel[20]; int8_t mdir;                     // Umschalter unter dem Wert (Lampe): Beschriftung, Pfeil links (-1) oder rechts (+1), 0 = keiner
  float bigCqw = 25, bigTop = 35, subTop = 66;      // Schriftgröße (cqw) und Lage (cqh) des großen Werts / der Zusatzzeile
  float arc = -1; bool knob = false;               // Bogen: Anteil 0..1, negativ = ohne Bogen
  bool pm = false;                                 // Knöpfe − und +
  bool unav = false;
  bool pinMenu = false;                            // Uhr-Ansicht: statt „Zurück“ ein kleiner Menü-Knopf
  int nOpts = 0, iOpt = 0;
};

// Farben des Menüs (wie im CSS), vor dem Zeichnen durch das Design-Filter geschickt
#define UI_C_MAIN   0xffb066
#define UI_C_TTL    0xe89a55
#define UI_C_BIG    0xffc58a
#define UI_C_SUB    0xc9844a
#define UI_C_FAINT  0x8a5428
#define UI_C_BACK   0xa86a38
#define UI_C_LINE   0xb66a2e
#define UI_C_DOT    0x4a2a14
#define UI_C_DOTON  0xff9a3c
#define UI_C_ARCBG  0x3a1d0a
#define UI_C_ARC    0xff8a2a

static inline float uiFitPx(const UiFont& ft, const char* s, float px, float maxW) {
  float w = uiTextW(ft, s, px);
  if (w > maxW && w > 0) px = px * maxW / w;
  return px < 9 ? 9 : px;
}
// Text mit Schein (so wie text-shadow 0 0 3cqw rgba(255,120,20,.65))
static inline void uiGlowText(UiFb& f, const char* s, float cx, float top, float px, float lh, uint32_t rgb, float glowAlpha) {
  uiText(f, UI_FONT_LIGHT, s, cx, top, px, uiCol(rgb), 255, lh, uiCol(0xff7814), (uint32_t)(glowAlpha * 255), 3 * UI_CQ);
}
// Zeile umbrechen: höchstens zwei Zeilen
static inline int uiWrap2(const UiFont& ft, const char* s, float px, float maxW, char* l1, char* l2, int cap) {
  l1[0] = l2[0] = 0;
  if (uiTextW(ft, s, px) <= maxW) { strncpy(l1, s, cap - 1); l1[cap - 1] = 0; return 1; }
  int n = (int)strlen(s), cut = -1;
  for (int i = 0; i < n; i++) {
    if (s[i] != ' ') continue;
    char tmp[64]; int len = i < 63 ? i : 63; memcpy(tmp, s, len); tmp[len] = 0;
    if (uiTextW(ft, tmp, px) <= maxW) cut = i; else break;
  }
  if (cut < 0) { strncpy(l1, s, cap - 1); l1[cap - 1] = 0; return 1; }
  memcpy(l1, s, cut < cap - 1 ? cut : cap - 1); l1[cut < cap - 1 ? cut : cap - 1] = 0;
  strncpy(l2, s + cut + 1, cap - 1); l2[cap - 1] = 0;
  return 2;
}
static inline void uiSubText(UiFb& f, const char* s, float topCqh, float sizeCqw = 8.5f, uint32_t rgb = UI_C_SUB) {
  if (!*s) return;
  float px = sizeCqw * UI_CQ, maxW = 70 * UI_CQ;
  char a[56], b[56];
  int n = uiWrap2(UI_FONT_REG, s, px, maxW, a, b, 56);
  float top = topCqh * UI_CQ, lh = 1.15f;
  uiText(f, UI_FONT_REG, a, 120, top, uiFitPx(UI_FONT_REG, a, px, 90 * UI_CQ), uiCol(rgb), 255, lh);
  if (n > 1) uiText(f, UI_FONT_REG, b, 120, top + lh * px, uiFitPx(UI_FONT_REG, b, px, 90 * UI_CQ), uiCol(rgb), 255, lh);
}
static inline void uiDots(UiFb& f, int n, int cur) {                 // unten, waagerecht
  if (n <= 1) return;
  float d = 2.6f * UI_CQ, gap = 3 * UI_CQ;
  if (n * d + (n - 1) * gap > 160) gap = (160 - n * d) / (n - 1);
  float w = n * d + (n - 1) * gap, x = 120 - w / 2 + d / 2, y = 240 - 6 * UI_CQ - d / 2;
  for (int i = 0; i < n; i++) {
    float cx = x + i * (d + gap);
    if (i == cur) { uiDisc(f, cx, y, d / 2 + 2 * UI_CQ, uiCol(0xff7a1a), 60); uiDisc(f, cx, y, d / 2, uiCol(UI_C_DOTON)); }
    else uiDisc(f, cx, y, d / 2, uiCol(UI_C_DOT));
  }
}
static inline void uiVDots(UiFb& f, int n, int cur) {                // rechts, senkrecht
  if (n <= 1) return;
  float d = 2.6f * UI_CQ, gap = 3 * UI_CQ;
  float h = n * d + (n - 1) * gap, y = 120 - h / 2 + d / 2, x = 240 - 5 * UI_CQ - d / 2;
  for (int i = 0; i < n; i++) {
    float cy = y + i * (d + gap);
    if (i == cur) { uiDisc(f, x, cy, d / 2 + 2 * UI_CQ, uiCol(0xff7a1a), 60); uiDisc(f, x, cy, d / 2, uiCol(UI_C_DOTON)); }
    else uiDisc(f, x, cy, d / 2, uiCol(UI_C_DOT));
  }
}
static inline void uiArcKnob(UiFb& f, float frac) {                  // Anfasser auf dem Ring
  float fr = frac < 0 ? 0 : frac > 1 ? 1 : frac;
  float R = 44 * UI_CQ;
  float th = (135 + 270 * fr) * 0.01745329f, kx = 120 + R * cosf(th), ky = 120 + R * sinf(th), kr = 5.4f * UI_CQ;
  uiDisc(f, kx, ky, kr + 3, uiCol(0xff6a00), 70);
  uiDisc(f, kx, ky, kr, uiCol(0xff7a1a));
  uiDisc(f, kx, ky, kr - 1.5f * UI_CQ, uiCol(0xffd9ae));
}
static inline void uiArcGauge(UiFb& f, float frac, bool knob) {      // Ring wie der SVG-Bogen: Radius 44 von 100, 270° ab 135°
  float fr = frac < 0 ? 0 : frac > 1 ? 1 : frac;
  float R = 44 * UI_CQ, w = 3 * UI_CQ;
  uiArc(f, 120, 120, R, w, 135, 270, uiCol(UI_C_ARCBG));
  float sw = (fr < 0.01f ? 0.01f : fr) * 270;
  uiArc(f, 120, 120, R, w + 3, 135, sw, uiCol(0xff6a00), 50);        // Schein
  uiArc(f, 120, 120, R, w, 135, sw, uiCol(UI_C_ARC));
  if (knob) uiArcKnob(f, fr);
}
static inline void uiPill(UiFb& f, const char* txt, float topCqh, UiHits* hits, const char* act, bool warn = false) {
  float px = 8 * UI_CQ;
  float tw = uiTextW(UI_FONT_REG, txt, px), w = tw + 12 * UI_CQ + 2, h = px * 1.17f + 3 * UI_CQ + 2;
  float x = 120 - w / 2, y = topCqh * UI_CQ;
  if (warn) uiRRect(f, x, y, w, h, h / 2, uiCol(0x6a2a08), 255, uiCol(0xff7a1a), 255, 1.2f);
  else      uiRRect(f, x, y, w, h, h / 2, 0, 0, uiCol(UI_C_LINE), 255, 1.2f);
  uiText(f, UI_FONT_REG, txt, 120, y + 1 + 1.5f * UI_CQ, px, uiCol(warn ? 0xffd2a6 : UI_C_MAIN), 255, 1.17f);
  if (hits) hits->add((int)x - 12, (int)y - 10, (int)(x + w) + 12, (int)(y + h) + 10, act);
}
static inline void uiPlusMinus(UiFb& f, UiHits* hits) {
  float cy = 120, a = 8.5f, t = 1.3f;
  float lx = 3 * UI_CQ + 9 * UI_CQ, rx = 240 - 3 * UI_CQ - 9 * UI_CQ;
  uiRRect(f, lx - a, cy - t, 2 * a, 2 * t, t, uiCol(UI_C_MAIN), 255, 0, 0, 0);                       // −
  uiRRect(f, rx - a, cy - t, 2 * a, 2 * t, t, uiCol(UI_C_MAIN), 255, 0, 0, 0);                       // +
  uiRRect(f, rx - t, cy - a, 2 * t, 2 * a, t, uiCol(UI_C_MAIN), 255, 0, 0, 0);
  if (hits) { hits->add(0, 78, 62, 165, "minus"); hits->add(178, 78, 240, 165, "plus"); }
}
static inline void uiBackLabel(UiFb& f, UiHits* hits) {
  float px = 7.5f * UI_CQ;
  uiText(f, UI_FONT_REG, LT("Zurück","Back"), 120, 7 * UI_CQ + 1.0f * UI_CQ, px, uiCol(UI_C_BACK), 255, 1.17f);
  if (hits) hits->add(55, 0, 185, 52, "back");
}

// ---- Raumansicht ----
// Körper = alles, was zur Karte gehört und sich beim Wischen mit ihr bewegt.
// Zubehör (Punkte, Knöpfe, Anfasser) kommt nur auf die ruhende Karte in der Mitte.
static inline void uiDrawRoomBody(UiFb& f, const UiRoomFace& r) {
  uiBackdrop(f);
  uiText(f, UI_FONT_REG, r.floor, 120, 25 * UI_CQ, uiFitPx(UI_FONT_REG, r.floor, 8 * UI_CQ, 160), uiCol(UI_C_SUB), 255, 1.17f);
  size_t L = strlen(r.room);                                           // Länge in Zeichen (UTF-8 grob)
  int n = 0; for (size_t i = 0; i < L; i++) if (((uint8_t)r.room[i] & 0xC0) != 0x80) n++;
  float size = n > 11 ? 11 : n > 8 ? 14 : 17;
  float px = uiFitPx(UI_FONT_LIGHT, r.room, size * UI_CQ, 80 * UI_CQ);
  uiGlowText(f, r.room, 120, 38 * UI_CQ, px, 1.0f, UI_C_BIG, 0.6f);
  uiSubText(f, r.sub, 64);
}
static inline void uiDrawRoomChrome(UiFb& f, const UiRoomFace& r, UiHits* hits) {
  uiVDots(f, r.nFloors, r.iFloor);
  uiDots(f, r.nRooms, r.iRoom);
  if (hits) hits->add(60, 0, 180, 50, "clock");                       // oben: unsichtbarer Knopf zurück zur Uhr
}
static inline void uiDrawRoom(UiFb& f, const UiRoomFace& r, bool centre, UiHits* hits) {
  uiDrawRoomBody(f, r);
  if (centre) uiDrawRoomChrome(f, r, hits);
}

// ---- Farbkreis: ganzes Display, Farbton im Kreis herum, Sättigung nach außen (wie die virtuelle Uhr) ----
static uint16_t* uiWheelBuf = nullptr;
static inline void uiWheelBuild(uint16_t* out) {
  for (int y = 0; y < UI_H; y++)
    for (int x = 0; x < UI_W; x++) {
      float dx = x + 0.5f - 120, dy = y + 0.5f - 120, dist = sqrtf(dx * dx + dy * dy);
      float cov = 120.5f - dist;
      if (cov <= 0) { out[y * UI_W + x] = 0; continue; }
      if (cov > 1) cov = 1;
      float s = dist / 120; if (s > 1) s = 1;
      float h = atan2f(dx, -dy) * 57.29578f; if (h < 0) h += 360;
      float h6 = h / 60; int i = (int)h6; float fr = h6 - i;
      float p = 1 - s, q = 1 - s * fr, t = 1 - s * (1 - fr), r, g, b;
      switch (i % 6) { case 0: r = 1; g = t; b = p; break; case 1: r = q; g = 1; b = p; break; case 2: r = p; g = 1; b = t; break;
                       case 3: r = p; g = q; b = 1; break; case 4: r = t; g = p; b = 1; break; default: r = 1; g = p; b = q; }
      out[y * UI_W + x] = uiRgb565(((uint32_t)uiClamp8(r * 255 * cov) << 16) | ((uint32_t)uiClamp8(g * 255 * cov) << 8) | uiClamp8(b * 255 * cov));
    }
}
static inline void uiDrawWheel(UiFb& f, float hue, float sat, bool pick) {
  if (!uiWheelBuf) { uiWheelBuf = (uint16_t*)UI_ALLOC(UI_W * UI_H * 2); if (uiWheelBuf) uiWheelBuild(uiWheelBuf); }
  if (uiWheelBuf) memcpy(f.p, uiWheelBuf, UI_W * UI_H * 2); else uiWheelBuild(f.p);
  if (pick) {                                                            // Markierung: weißer Ring mit dunklem Schatten
    float a = hue * 0.01745329f, rr = (sat < 0 ? 0 : sat > 100 ? 100 : sat) / 100 * 120;
    float mx = 120 + rr * sinf(a), my = 120 - rr * cosf(a);
    uiRing(f, mx, my, 6.24f, 5.0f, 0x000000, 90);
    uiRing(f, mx, my, 6.24f, 1.92f, 0xffffff, 255);
  }
}

// ---- Geräteansicht ----
static inline void uiDrawDevBody(UiFb& f, const UiDevFace& d) {
  if (d.wheel) { uiDrawWheel(f, d.whue, d.wsat, d.wpick); return; }
  uiBackdrop(f);
  if (d.arc >= 0) uiArcGauge(f, d.arc, false);
  float tpx = uiFitPx(UI_FONT_REG, d.title, 8.5f * UI_CQ, 84 * UI_CQ);
  uiText(f, UI_FONT_REG, d.title, 120, 21 * UI_CQ, tpx, uiCol(UI_C_TTL), 255, 1.1f);
  // großer Wert, optional mit kleinem Zusatz (%, °, K) auf derselben Grundlinie
  float bpx = d.bigCqw * UI_CQ;
  float maxW = 76 * UI_CQ;
  float wb = uiTextW(UI_FONT_LIGHT, d.big, bpx), spx = 12 * UI_CQ * (bpx / (25 * UI_CQ)), ws = d.small[0] ? uiTextW(UI_FONT_LIGHT, d.small, spx) : 0;
  if (wb + ws > maxW) { float k = maxW / (wb + ws); bpx *= k; spx *= k; wb *= k; ws *= k; }
  float baseline = uiBaseline(UI_FONT_LIGHT, d.bigTop * UI_CQ, bpx, 1.0f);
  float x0 = 120 - (wb + ws) / 2;
  uiTextBase(f, UI_FONT_LIGHT, d.big, x0, baseline, bpx, uiCol(UI_C_BIG), 255, uiCol(0xff7814), (uint32_t)(0.65f * 255), 3 * UI_CQ, UI_LEFT);
  if (d.small[0]) uiTextBase(f, UI_FONT_LIGHT, d.small, x0 + wb, baseline, spx, uiCol(UI_C_BIG), 255, uiCol(0xff7814), (uint32_t)(0.65f * 255), 3 * UI_CQ, UI_LEFT);
  uiSubText(f, d.sub, d.subTop);
}
// Umschalter Helligkeit <-> Farbtemperatur: Pfeil und Beschriftung in der Zusatzfarbe, mittig unter dem Wert (63 cqh, 7 cqw)
static inline void uiModeButton(UiFb& f, const char* txt, int dir, UiHits* hits) {
  float px = 7 * UI_CQ, top = 63 * UI_CQ, lh = 1.15f;
  float tw = uiTextW(UI_FONT_REG, txt, px), cw = 0.34f * px, gap = 0.30f * px, total = tw + gap + cw;
  float x0 = 120 - total / 2;
  float tcx = dir < 0 ? x0 + cw + gap + tw / 2 : x0 + tw / 2;
  uiText(f, UI_FONT_REG, txt, tcx, top, px, uiCol(UI_C_SUB), 255, lh);
  float base = uiBaseline(UI_FONT_REG, top, px, lh), cy = base - 0.30f * px, hh = 0.30f * px;
  float cxa = dir < 0 ? x0 : x0 + tw + gap, cxb = dir < 0 ? x0 + cw : x0 + tw + gap + cw;   // Spitze und offene Seite
  float tipx = dir < 0 ? cxa : cxb, openx = dir < 0 ? cxb : cxa;
  for (int s = 0; s <= 12; s++) {                                         // zwei Striche aus kleinen Scheiben
    float t = s / 12.0f, x = openx + (tipx - openx) * t, dy = hh * (1 - t);
    uiDisc(f, x, cy - dy, 0.8f, uiCol(UI_C_SUB));
    uiDisc(f, x, cy + dy, 0.8f, uiCol(UI_C_SUB));
  }
  if (hits) hits->add(62, (int)(top - 5), 178, (int)(top + px * lh + 2), "cmode");
}
static inline void uiMenuLabel(UiFb& f, UiHits* hits) {
  float px = 7.5f * UI_CQ;
  uiText(f, UI_FONT_REG, LT("Menü","Menu"), 120, 7 * UI_CQ + 1.0f * UI_CQ, px, uiCol(UI_C_BACK), 255, 1.17f);
  if (hits) hits->add(80, 0, 160, 44, "menu");
}
static inline void uiDrawDevChrome(UiFb& f, const UiDevFace& d, UiHits* hits) {
  if (d.wheel) { if (hits) hits->add(0, 0, 240, 240, "wheel"); return; }   // Farbkreis: das ganze Display ist die Fläche
  if (d.arc >= 0 && d.knob) uiArcKnob(f, d.arc);                       // Anfasser (liegt unter den Knöpfen)
  if (d.pinMenu) uiMenuLabel(f, hits); else uiBackLabel(f, hits);
  if (d.mdir && !d.unav) uiModeButton(f, d.mlabel, d.mdir, hits);
  if (d.pill[0] && !d.unav) uiPill(f, d.pill, 78, hits, "toggle");
  if (d.pm && !d.unav) uiPlusMinus(f, hits);
  uiDots(f, d.nOpts, d.iOpt);
}
static inline void uiDrawDev(UiFb& f, const UiDevFace& d, bool centre, UiHits* hits) {
  uiDrawDevBody(f, d);
  if (centre) uiDrawDevChrome(f, d, hits);
}

// ---- Rückfrage (Drucker-Steckdose ausschalten) ----
static inline void uiDrawConfirm(UiFb& f, const char* name, bool busy, UiHits* hits) {
  uiBackdrop(f);
  char t[64]; snprintf(t, sizeof t, "%s ausschalten?", name);
  uiText(f, UI_FONT_REG, t, 120, 19 * UI_CQ, uiFitPx(UI_FONT_REG, t, 8.5f * UI_CQ, 84 * UI_CQ), uiCol(UI_C_TTL), 255, 1.1f);
  uiSubText(f, busy ? LT("Achtung, es läuft gerade ein Druck.","Warning: a print is running.") : LT("Die Steckdose geht aus.","The outlet will switch off."), 32, 7.5f);
  float px = 8 * UI_CQ, bh = px * 1.17f + 2.4f * UI_CQ + 2, y = 56 * UI_CQ;
  struct B { const char* t; bool warn; const char* act; } bs[2] = { {LT("Ausschalten","Switch off"), true, "off"}, {LT("Abbrechen","Cancel"), false, "cancel"} };
  for (auto& b : bs) {
    float tw = uiTextW(UI_FONT_REG, b.t, px), w = tw + 12 * UI_CQ + 2, x = 120 - w / 2;
    if (b.warn) uiRRect(f, x, y, w, bh, bh / 2, uiCol(0x6a2a08), 255, uiCol(0xff7a1a), 255, 1.2f);
    else        uiRRect(f, x, y, w, bh, bh / 2, 0, 0, uiCol(UI_C_LINE), 255, 1.2f);
    uiText(f, UI_FONT_REG, b.t, 120, y + 1 + 1.2f * UI_CQ, px, uiCol(b.warn ? 0xffd2a6 : UI_C_MAIN), 255, 1.17f);
    if (hits) hits->add((int)x - 10, (int)y - 6, (int)(x + w) + 10, (int)(y + bh) + 6, b.act);
    y += bh + 3 * UI_CQ;
  }
}

// ---- Alarm-Popup (wie .ui.al der virtuellen Uhr) ----
// Feste Farben, sie laufen nicht durch das Design-Filter. Mitte: Titel, Zähler, Halte-Knopf, Schließen.
// Außen: pulsierende Glocke, 96×96 Pixel in der Mitte jedes Displays (Maße der SVG-Glocke: Kasten 24, Maßstab 3,8).
struct UiAlert {
  char title[64]; char btn[40]; char btnS[40]; // Titel, Knopftext (z. B. "Tür öffnen (halten)"), Kurzform ohne "(halten)" für lange Namen
  int left;                                    // Restsekunden
  bool hasAct; float hold;                     // Knopf vorhanden; Haltefortschritt 0..1
  uint8_t done;                                // 0 offen, 1 geöffnet, 2 fehlgeschlagen
  uint32_t pulse;                              // Deckkraft des Titels 0..255
  bool cam, img; int zoomK;                    // Kamera-Alarm (Bild liegt schon im Puffer); Bild vorhanden; Zoomstufe -2..5 (Faktor 1,3 hoch k)
};

// Pillenknopf, Unterkante bei y = bottom. hold > 0: Füllung von links (Halten). out = x, y, w, h.
static inline void uiAlertBtn(UiFb& f, const char* txt, float px, float padX, float padY, float lw, float bottom, float maxW,
                              uint32_t bgRgb, uint32_t bgA, uint32_t lineRgb, uint32_t txtRgb, float hold, float out[4]) {
  float fpx = uiFitPx(UI_FONT_REG, txt, px, maxW - 2 * padX - 2 * lw);
  float tw = uiTextW(UI_FONT_REG, txt, fpx), w = tw + 2 * padX + 2 * lw, h = fpx * 1.17f + 2 * padY + 2 * lw;
  float x = 120 - w / 2, y = bottom - h;
  if (bgA) uiRRect(f, x, y, w, h, h / 2, bgRgb, bgA, 0, 0, 0);
  if (hold > 0) uiRRect(f, x + lw, y + lw, w - 2 * lw, h - 2 * lw, h / 2 - lw, 0xff9a3c, 153, 0, 0, 0, x + lw + hold * (w - 2 * lw));
  uiRRect(f, x, y, w, h, h / 2, 0, 0, lineRgb, 255, lw);
  uiText(f, UI_FONT_REG, txt, 120, y + lw + padY, fpx, txtRgb, 255, 1.17f);
  out[0] = x; out[1] = y; out[2] = w; out[3] = h;
}

// Kamera-Alarm in der Mitte: das Bild (oder Schwarz) liegt schon im Puffer. Darüber oben die Zoom-Knöpfe, unten in der Mitte das X
// (schließt) und, wenn die Regel eine Aktion hat, der Aktionsknopf. Kein Zähler.
static inline void uiDrawAlertCam(UiFb& f, const UiAlert& a, UiHits* hits) {
  if (hits) hits->n = 0;
  const float zy = 30, zr = 14, xs[2] = { 84, 156 };
  for (int k = 0; k < 2; k++) {
    uiRRect(f, xs[k] - zr, zy - zr, 2 * zr, 2 * zr, zr, 0x000000, 150, 0xff9a3c, 255, 1.7f);
    uiRect(f, (int)(xs[k] - 6), (int)(zy - 1), 12, 2, 0xffd2a6, 255);
    if (k) uiRect(f, (int)(xs[k] - 1), (int)(zy - 6), 2, 12, 0xffd2a6, 255);
    if (hits) hits->add((int)(xs[k] - zr - 6), 4, (int)(xs[k] + zr + 6), (int)(zy + zr + 8), k ? "zin" : "zout");
  }
  char zl[16]; snprintf(zl, sizeof zl, "%.1fx", powf(1.3f, (float)a.zoomK));
  for (char* q = zl; *q; q++) if (*q == '.') *q = ',';
  uiRRect(f, 99, zy - 10, 42, 20, 10, 0x000000, 150, 0, 0, 0);
  uiText(f, UI_FONT_REG, zl, 120, zy - 7.5f, 6.2f * UI_CQ, 0xffd2a6, 255, 1.17f);
  if (!a.img) {                                                  // noch kein Bild: Titel zeigen, damit man weiß, worum es geht
    char l1[64], l2[64];
    int n = uiWrap2(UI_FONT_REG, a.title, 11 * UI_CQ, 184, l1, l2, 64);
    uiText(f, UI_FONT_REG, l1, 120, 84, uiFitPx(UI_FONT_REG, l1, 11 * UI_CQ, 190), 0xffe2c2, a.pulse, 1.05f);
    if (n > 1) uiText(f, UI_FONT_REG, l2, 120, 84 + 1.05f * 11 * UI_CQ, uiFitPx(UI_FONT_REG, l2, 11 * UI_CQ, 200), 0xffe2c2, a.pulse, 1.05f);
  }
  float box[4];
  if (a.hasAct) {
    uint32_t bgRgb = 0x000000, bgA = 190, lineRgb = 0xff9a3c, txtRgb = 0xffd2a6;
    const char* label = a.btn; float hold = a.hold;
    if (a.btnS[0] && uiFitPx(UI_FONT_REG, a.btn, 8.4f * UI_CQ, 196 - 14 * UI_CQ - 3) < 14) label = a.btnS;
    if (a.done == 1)      { bgRgb = 0x2d6a3a; bgA = 255; lineRgb = 0x8ee09f; txtRgb = 0xe6ffe9; label = LT("Geöffnet","Opened"); hold = 0; }
    else if (a.done == 2) { bgRgb = 0x6a2a08; bgA = 255; lineRgb = 0xff7a1a; label = LT("Fehlgeschlagen","Failed"); hold = 0; }
    uiAlertBtn(f, label, 8.4f * UI_CQ, 7 * UI_CQ, 2 * UI_CQ, 0.7f * UI_CQ, 176, 196, bgRgb, bgA, lineRgb, txtRgb, hold, box);
    if (hits) hits->add((int)box[0] - 10, (int)box[1] - 10, (int)(box[0] + box[2]) + 10, 184, "aopen");
  }
  const float cx = 120, cy = 208;
  uiRRect(f, cx - 15, cy - 15, 30, 30, 15, 0x000000, 160, 0xc9844a, 255, 1.7f);
  for (float t = -6; t <= 6; t += 0.75f) { uiDisc(f, cx + t, cy + t, 1.0f, 0xffd2a6); uiDisc(f, cx + t, cy - t, 1.0f, 0xffd2a6); }
  if (hits) hits->add(90, 188, 150, 239, "aclose");
}

static inline void uiDrawAlert(UiFb& f, const UiAlert& a, UiHits* hits) {
  if (a.cam) { uiDrawAlertCam(f, a, hits); return; }
  memset(f.p, 0, (size_t)UI_W * UI_H * 2);
  if (hits) hits->n = 0;
  float px = 11 * UI_CQ, lh = 1.05f, top = 14 * UI_CQ;
  char l1[64], l2[64];
  int n = uiWrap2(UI_FONT_REG, a.title, px, 184, l1, l2, 64);
  uiText(f, UI_FONT_REG, l1, 120, top, uiFitPx(UI_FONT_REG, l1, px, 190), 0xffe2c2, a.pulse, lh);
  if (n > 1) uiText(f, UI_FONT_REG, l2, 120, top + lh * px, uiFitPx(UI_FONT_REG, l2, px, 200), 0xffe2c2, a.pulse, lh);
  float ctop = 31 * UI_CQ, tb = top + n * lh * px + 3;           // bei zwei Titelzeilen rutscht der Zähler nach unten
  if (tb > ctop) ctop = tb;
  char c[24]; snprintf(c, sizeof c, "noch %d s", a.left);
  uiText(f, UI_FONT_REG, c, 120, ctop, 6.5f * UI_CQ, 0xffd2a6, 255, 1.17f);
  float box[4];
  if (a.hasAct) {
    uint32_t bgRgb = 0, bgA = 0, lineRgb = 0xff9a3c, txtRgb = 0xffd2a6;
    const char* label = a.btn; float hold = a.hold;
    if (a.btnS[0] && uiFitPx(UI_FONT_REG, a.btn, 8.4f * UI_CQ, 196 - 14 * UI_CQ - 3) < 14) label = a.btnS;   // sonst würde die Schrift winzig
    if (a.done == 1)      { bgRgb = 0x2d6a3a; bgA = 255; lineRgb = 0x8ee09f; txtRgb = 0xe6ffe9; label = LT("Geöffnet","Opened"); hold = 0; }
    else if (a.done == 2) { bgRgb = 0x6a2a08; bgA = 255; lineRgb = 0xff7a1a; label = LT("Fehlgeschlagen","Failed"); hold = 0; }
    uiAlertBtn(f, label, 8.4f * UI_CQ, 7 * UI_CQ, 2 * UI_CQ, 0.7f * UI_CQ, 180, 196, bgRgb, bgA, lineRgb, txtRgb, hold, box);
    if (hits) hits->add((int)box[0] - 10, (int)box[1] - 10, (int)(box[0] + box[2]) + 10, 187, "aopen");
  }
  uiAlertBtn(f, LT("Schließen","Close"), 6.6f * UI_CQ, 5 * UI_CQ, 1.2f * UI_CQ, 0.7f * UI_CQ, 213.6f, 196, 0, 0, 0x8a5428, 0xc9844a, 0, box);
  if (hits) hits->add(55, 190, 185, 239, "aclose");
}

// Karte für wartende Folge-Alarme auf dem Seitendisplay: Titel des nächsten und wie viele noch folgen
static inline void uiDrawAlertSide(UiFb& f, const char* title, int more) {
  memset(f.p, 0, (size_t)UI_W * UI_H * 2);
  char l1[64], l2[64];
  uiText(f, UI_FONT_REG, LT("Als Nächstes","Up next"), 120, 46, 15, 0xff9a3c, 255, 1.1f);
  int n = uiWrap2(UI_FONT_REG, title, 25, 190, l1, l2, 64);
  uiText(f, UI_FONT_REG, l1, 120, 82, uiFitPx(UI_FONT_REG, l1, 25, 200), 0xffe2c2, 255, 1.1f);
  if (n > 1) uiText(f, UI_FONT_REG, l2, 120, 82 + 28, uiFitPx(UI_FONT_REG, l2, 25, 200), 0xffe2c2, 255, 1.1f);
  if (more > 0) { char c[24]; snprintf(c, sizeof c, "+%d weitere", more); uiText(f, UI_FONT_REG, c, 120, 168, 15, 0xffd2a6, 255, 1.1f); }
}

// Glocke samt Schein einmal berechnen (bei voller Deckkraft); je Pulsschritt nur noch abdunkeln
#define UI_BELL   96
#define UI_BELL_X 72
static uint16_t* uiBellBase = nullptr;
static inline float uiSegD2(float px, float py, float ax, float ay, float bx, float by) {
  float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
  float t = l2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  float qx = ax + t * dx - px, qy = ay + t * dy - py;
  return qx * qx + qy * qy;
}
static inline bool uiBellBuild() {
  if (uiBellBase) return true;
  const int N = UI_BELL;
  uint8_t* core = (uint8_t*)UI_ALLOC(N * N);
  uint8_t* tmp = (uint8_t*)UI_ALLOC(N * N);
  uint16_t* base = (uint16_t*)UI_ALLOC(N * N * 2);
  if (!core || !tmp || !base) { free(core); free(tmp); free(base); return false; }
  float P[48][2]; int pn = 0;                                      // Körper: Linienzug in Maßstab-Pixeln
  float C[10][2]; int cn = 0;                                      // Klöppel
  auto add = [&](float (*A)[2], int& k, float x, float y) { A[k][0] = 2.4f + 3.8f * x; A[k][1] = 2.4f + 3.8f * y; k++; };
  add(P, pn, 6, 16); add(P, pn, 6, 11);
  for (int k = 1; k <= 16; k++) { float th = (180 + 180.0f * k / 16) * 0.0174532925f; add(P, pn, 12 + 6 * cosf(th), 11 + 6 * sinf(th)); }
  add(P, pn, 18, 16); add(P, pn, 19.8f, 18.2f); add(P, pn, 4.2f, 18.2f); add(P, pn, 6, 16);
  for (int k = 0; k <= 8; k++) { float th = (180 - 180.0f * k / 8) * 0.0174532925f; add(C, cn, 12 + 2 * cosf(th), 20.5f + 2 * sinf(th)); }
  const float hw = 0.75f * 3.8f;                                   // halbe Strichbreite (1,5 im Kasten von 24)
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    float px = x + 0.5f, py = y + 0.5f, best = 1e9f;
    for (int k = 0; k + 1 < pn; k++) { float d = uiSegD2(px, py, P[k][0], P[k][1], P[k + 1][0], P[k + 1][1]); if (d < best) best = d; }
    for (int k = 0; k + 1 < cn; k++) { float d = uiSegD2(px, py, C[k][0], C[k][1], C[k + 1][0], C[k + 1][1]); if (d < best) best = d; }
    core[y * N + x] = (uint8_t)uiCov(hw + 0.5f - sqrtf(best));
  }
  const int R = 7; float kw[R + 1], sum = 0;                       // Schein: Gauß, Sigma 2,4 Pixel (drop-shadow 2cqw)
  for (int i = 0; i <= R; i++) { kw[i] = expf(-(float)(i * i) / (2 * 2.4f * 2.4f)); sum += i ? 2 * kw[i] : kw[i]; }
  for (int i = 0; i <= R; i++) kw[i] /= sum;
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    float acc = 0;
    for (int j = -R; j <= R; j++) { int xx = x + j; if (xx >= 0 && xx < N) acc += core[y * N + xx] * kw[j < 0 ? -j : j]; }
    tmp[y * N + x] = (uint8_t)(acc + 0.5f);
  }
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    float acc = 0;
    for (int j = -R; j <= R; j++) { int yy = y + j; if (yy >= 0 && yy < N) acc += tmp[yy * N + x] * kw[j < 0 ? -j : j]; }
    float g = acc / 255.0f * 0.55f, c = core[y * N + x] / 255.0f;
    float r = 255 * g * (1 - c) + 255 * c, gg = 120 * g * (1 - c) + 176 * c, b = 20 * g * (1 - c) + 102 * c;
    base[y * N + x] = uiRgb565(((uint32_t)uiClamp8(r) << 16) | ((uint32_t)uiClamp8(gg) << 8) | uiClamp8(b));
  }
  free(core); free(tmp);
  uiBellBase = base;
  return true;
}
// a256: 0..256 (Deckkraft)
static inline void uiBellFrame(uint16_t* out, uint32_t a256) {
  for (int i = 0; i < UI_BELL * UI_BELL; i++) {
    uint16_t p = uiBellBase[i];
    uint32_t r = ((p >> 11) & 31) * a256 >> 8, g = ((p >> 5) & 63) * a256 >> 8, b = (p & 31) * a256 >> 8;
    out[i] = (uint16_t)((r << 11) | (g << 5) | b);
  }
}
