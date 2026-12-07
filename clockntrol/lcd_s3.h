// ============================================================
//  lcd_s3.h – Treiber der echten Uhr (nur ESP32-S3-Board)
//
//  Fünf runde GC9A01-Displays am gemeinsamen SPI-Bus, Touch (CST816) in der Mitte.
//  Erkenntnisse vom Aufbau (Projektdoku clock-n-trol-s3-hardware):
//   - 20 MHz SPI-Takt; 27 und 40 MHz machen Fehler
//   - alle CS-Leitungen vor dem ersten begin() auf HIGH, sonst hören Displays mit
//   - gemeinsamer Reset einmal von Hand; die Treiber bekommen keinen RST-Pin,
//     sonst löscht jedes begin() die schon fertigen Displays
//   - das Mitte-Modul zieht CS mit ca. 4,7 kOhm nach GND (unkritisch)
//
//  Stufe 2: Watchface mit den Nixie-Ziffern aus dem Designer (JPEG je Ziffer, im
//  Flash unter /design), Räume und Geräte wie in der virtuellen Uhr, Bedienung per
//  Wischen und Tippen. Der Inhalt kommt aus derselben Navigation wie /sim (nav.h).
//  Beim Board für den Entwickler-ESP32 (DISPLAY_VIRTUAL) bleibt diese Datei leer.
//
//  Benötigt die Arduino-Bibliothek "JPEGDEC" (Larry Bank, Bibliotheksverwalter).
//  Muss nach nav.h eingebunden werden.
// ============================================================
#pragma once
#include "hardware.h"

#if !DISPLAY_VIRTUAL
#include <Arduino.h>
#include <Wire.h>
#include <LittleFS.h>
#include <time.h>
#include <Arduino_GFX_Library.h>
#include <JPEGDEC.h>
#include "mbedtls/base64.h"
#include "esp_heap_caps.h"

static inline void* lcdAlloc(size_t n) {               // bevorzugt PSRAM
  void* p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
  return p ? p : malloc(n);
}
#define UI_ALLOC(n) lcdAlloc(n)
#include "ui_screens.h"
#include "ui_anim.h"
#include "ui_analog.h"
#include "ui_tiles.h"

static const int8_t kLcdCs[LCD_COUNT] = PIN_LCD_CS;
// Die Bibliothek merkt sich das zuletzt gesetzte Zeichenfenster und überspringt es, wenn es gleich bleibt. Wer Fenster
// selbst über den Bus setzt (schnelle Wischbilder), muss die Bibliothek dieses Gedächtnis vergessen lassen.
class LcdGC9A01 : public Arduino_GC9A01 {
 public:
  using Arduino_GC9A01::Arduino_GC9A01;
  void forgetWindow() { _currentW = 0; _currentH = 0; }
};
static Arduino_GFX* lcd[LCD_COUNT];
static LcdGC9A01* lcdTft[LCD_COUNT];
static bool lcdUp = false;
static UiFb uiF[LCD_COUNT];                            // je Display ein Bildspeicher (PSRAM)
static bool lcdUiOk = false;

// Kartenspeicher für die Wisch-Animation (siehe "Karten" weiter unten)
#define LCD_NSLOT 7
struct LcdCard { uint16_t* p = nullptr; uint32_t sig = 0; };                 // sig 0 = ungültig
struct LcdScene { int mode = 0, fl = 0, room = 0, opt = 0; LcdCard c[LCD_NSLOT]; };
static LcdScene lcdScA, lcdScB;                        // A = aktuelle Ansicht, B = Ziel beim senkrechten Wischen
static uint16_t* lcdNew2 = nullptr;                    // Zielansicht der Mitte samt Zubehör
static uint16_t* lcdTmp = nullptr;                     // Arbeitspuffer
static uint16_t* lcdShown[LCD_COUNT];                  // senkrecht: was gerade auf dem Display steht (Zwischenbild)
static uint16_t* lcdNxt[LCD_COUNT];                    // nächstes Bild je Display (wird nach dem Senden zum aktuellen, Tausch mit uiF)
static Arduino_DataBus* lcdBus[LCD_COUNT];
static uint32_t tpZCount = 0;                          // Anzahl Fehlablesungen des Touch-Chips

#define LCD_BLACK 0x0000
static inline uint16_t lcdRgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// ---------------- Displays ----------------
inline void lcdBegin() {
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);

  for (int i = 0; i < LCD_COUNT; i++) { pinMode(kLcdCs[i], OUTPUT); digitalWrite(kLcdCs[i], HIGH); }

  pinMode(PIN_LCD_RST, OUTPUT);
  digitalWrite(PIN_LCD_RST, HIGH); delay(50);
  digitalWrite(PIN_LCD_RST, LOW);  delay(50);
  digitalWrite(PIN_LCD_RST, HIGH); delay(150);

  // erst die äußeren Displays, die Mitte zuletzt (wie im Hardware-Test)
  for (int k = 0; k < LCD_COUNT; k++) {
    int i = (k < LCD_COUNT - 1) ? (k < LCD_CENTER ? k : k + 1) : LCD_CENTER;
    Arduino_DataBus* bus = new Arduino_ESP32SPI(PIN_LCD_DC, kLcdCs[i], PIN_SPI_SCK, PIN_SPI_MOSI, GFX_NOT_DEFINED, FSPI);
    lcdBus[i] = bus;
    lcdTft[i] = new LcdGC9A01(bus, GFX_NOT_DEFINED, 0 /* Drehung */, true /* IPS */);
    lcd[i] = lcdTft[i];
    if (!lcd[i]->begin(LCD_SPI_HZ)) { Serial.printf("Display %d: begin() fehlgeschlagen\n", i + 1); return; }
    lcd[i]->fillScreen(LCD_BLACK);
  }
  lcdUp = true;

  // Bildspeicher und Hintergrund für die Menüs
  lcdUiOk = true;
  for (int i = 0; i < LCD_COUNT; i++) {
    uiF[i].p = (uint16_t*)lcdAlloc(UI_W * UI_H * 2);
    if (!uiF[i].p) lcdUiOk = false;
  }
  for (int k = 0; k < LCD_NSLOT; k++) {
    lcdScA.c[k].p = (uint16_t*)lcdAlloc(UI_W * UI_H * 2);
    lcdScB.c[k].p = (uint16_t*)lcdAlloc(UI_W * UI_H * 2);
    if (!lcdScA.c[k].p || !lcdScB.c[k].p) lcdUiOk = false;
  }
  for (int i = 0; i < LCD_COUNT; i++) { lcdNxt[i] = (uint16_t*)lcdAlloc(UI_W * UI_H * 2); if (!lcdNxt[i]) lcdUiOk = false; lcdShown[i] = (uint16_t*)lcdAlloc(UI_W * UI_H * 2); if (!lcdShown[i]) lcdUiOk = false; }
  lcdNew2 = (uint16_t*)lcdAlloc(UI_W * UI_H * 2);
  lcdTmp = (uint16_t*)lcdAlloc(UI_W * UI_H * 2);
  if (!lcdNew2 || !lcdTmp) lcdUiOk = false;
  uiSetTint(0, 1);
  uiMakeBackdrop();
  if (!uiBgBuf) lcdUiOk = false;
  Serial.printf("Menü-Bildspeicher: %s, freier PSRAM %u KB\n", lcdUiOk ? "ok" : "FEHLT", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}

// Text waagerecht zentriert; löscht vorher das Band, damit sich Zeilen überschreiben lassen
inline void lcdText(Arduino_GFX* g, const char* s, int y, uint8_t size, uint16_t fg, bool clearBand = true) {
  int16_t x1, y1; uint16_t w, h;
  g->setTextSize(size);
  g->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  if (clearBand) g->fillRect(24, y, 192, 8 * size, LCD_BLACK);
  g->setTextColor(fg);
  g->setCursor((240 - (int)w) / 2, y);
  g->print(s);
}

// ---------------- Touch (CST816, Adresse 0x15) ----------------
#define TP_ADDR 0x15
static bool    tpFound = false;
static uint8_t tpChip  = 0;
static uint32_t tpGuardUntil = 0;                      // Berührungen kurz nach dem Start ignorieren (Selbstkalibrierung des Chips)

inline bool tpWriteReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(TP_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

inline bool tpReadRegs(uint8_t reg, uint8_t* buf, size_t n) {
  Wire.beginTransmission(TP_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)TP_ADDR, (size_t)n) != n) return false;
  for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

inline void tpBegin() {
  pinMode(PIN_TOUCH_INT, INPUT_PULLUP);
  pinMode(PIN_TOUCH_RST, OUTPUT);
  digitalWrite(PIN_TOUCH_RST, LOW);  delay(10);
  digitalWrite(PIN_TOUCH_RST, HIGH); delay(60);
  Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL, 400000);
  tpFound = tpWriteReg(0xFE, 0x01);        // Auto-Standby aus, sonst antwortet der Chip nach 2 s nicht mehr
  uint8_t id = 0;
  if (tpReadRegs(0xA7, &id, 1)) tpChip = id; else tpFound = false;
  tpGuardUntil = millis() + 4000;                  // erste Sekunden nach dem Start: Berührungen ignorieren
}

// Gesten-IDs des CST816: 1 hoch, 2 runter, 3 links, 4 rechts, 5 Tipp, 0x0B Doppeltipp, 0x0C lang
struct TouchEv { uint8_t gesture; uint8_t fingers; int x, y; };

inline bool tpPoll(TouchEv& e) {
  uint8_t b[6];
  if (!tpFound || !tpReadRegs(0x01, b, 6)) return false;
  e.gesture = b[0];
  e.fingers = b[1] & 0x0F;
  e.x = ((b[2] & 0x0F) << 8) | b[3];
  e.y = ((b[4] & 0x0F) << 8) | b[5];
  return e.gesture != 0 || e.fingers != 0;
}

// Protokoll der letzten Touch-Ereignisse (abrufbar unter /api/touchlog), hilft beim Einstellen des Touch-Chips
struct TpLogE { uint32_t ms; uint8_t g, f, ev; int16_t x, y; char note; };
static TpLogE tpLogBuf[96];
static uint32_t tpLogCount = 0;
static inline void tpLogAdd(uint8_t g, uint8_t f, uint8_t ev, int x, int y, char note) {
  TpLogE& e = tpLogBuf[tpLogCount % 96];
  e.ms = millis(); e.g = g; e.f = f; e.ev = ev; e.x = x; e.y = y; e.note = note;
  tpLogCount++;
}
inline String tpLogText() {
  String o = "Touch-Chip ";
  o += tpFound ? "gefunden (Kennung 0x" + String(tpChip, HEX) + ")" : "NICHT gefunden";
  o += "\nms  Geste  Finger  Ereignis  x  y  Aktion (G = Geste verarbeitet, i = ignoriert, z = Fehlablesung, D = Anfasser gepackt)\n";
  uint32_t n = tpLogCount < 96 ? tpLogCount : 96, first = tpLogCount - n;
  for (uint32_t k = 0; k < n; k++) {
    const TpLogE& e = tpLogBuf[(first + k) % 96];
    char line[96];
    snprintf(line, sizeof line, "%lu  0x%02X  %u  %u  %d  %d  %c\n", (unsigned long)e.ms, e.g, e.f, e.ev, e.x, e.y, e.note ? e.note : '-');
    o += line;
  }
  o += "Fehlablesungen (z) seit Start: " + String(tpZCount) + "\n";
  o += "Laufzeit " + String(millis()) + " ms\n";
  return o;
}

inline const char* gestureName(uint8_t g) {
  switch (g) {
    case 0x01: return "Wisch hoch";
    case 0x02: return "Wisch runter";
    case 0x03: return "Wisch links";
    case 0x04: return "Wisch rechts";
    case 0x05: return "Tipp";
    case 0x0B: return "Doppeltipp";
    case 0x0C: return "Halten";
    default:   return "";
  }
}

// ---------------- Status (Start, Hotspot, IP) ----------------
static String   lcdLine3, lcdLine4;        // Status der Mitte (vom Hauptprogramm gesetzt)
static bool     lcdStatusDirty = true;

inline void lcdSetStatus(const String& l3, const String& l4) { lcdLine3 = l3; lcdLine4 = l4; lcdStatusDirty = true; }

inline void lcdDrawCenter(const char* fw) {
  Arduino_GFX* g = lcd[LCD_CENTER];
  lcdText(g, "Clock'n'Trol", 36, 2, lcdRgb(80, 220, 235));
  char v[24]; snprintf(v, sizeof v, "Firmware %s", fw);
  lcdText(g, v, 66, 2, lcdRgb(200, 200, 210));
  lcdText(g, lcdLine3.c_str(), 100, 2, lcdRgb(120, 230, 120));
  lcdText(g, lcdLine4.c_str(), 126, 2, lcdRgb(200, 200, 210));
  char t[24]; snprintf(t, sizeof t, tpFound ? "Touch 0x%02X" : "Touch fehlt", tpChip);
  lcdText(g, t, 160, 2, tpFound ? lcdRgb(120, 230, 120) : lcdRgb(255, 90, 90));
}

inline void lcdBoot(const char* fw) {
  if (!lcdUp) return;
  lcdSetStatus("startet ...", "");
  lcdDrawCenter(fw);
}

// ---------------- Design: Nixie-Ziffern (JPEG je Ziffer, 240×240) ----------------
// Der Designer legt sie als Base64-Text unter /design/<name>.txt ab (0-9, off, colon_on, colon_off).
static uint16_t* dsgImg[13];                           // 0-9, 10 = off, 11 = colon_on, 12 = colon_off (entpackt, RGB565)
static const char* const kDsgNames[13] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "off", "colon_on", "colon_off" };
static bool lcdDesignDirty = true;                     // Design neu laden (nach dem Speichern im Designer)
static uint32_t lcdDesignAt = 0;                       // Zeitpunkt der letzten Änderung (Upload besteht aus vielen Teilen)
static bool dsgOk = false, dsgH12 = false;
static JPEGDEC dsgJpeg;
static uint16_t* dsgTarget = nullptr;
static int dsgTW = UI_W, dsgTH = UI_H;                 // Größe des Zielpuffers (Ziffernbilder 240x240, Sprites des kompakten Designs kleiner)

static int dsgDraw(JPEGDRAW* d) {
  if (!dsgTarget) return 0;
  for (int y = 0; y < d->iHeight; y++) {
    int yy = d->y + y; if (yy >= dsgTH) break;
    int w = d->iWidth; if (d->x + w > dsgTW) w = dsgTW - d->x;
    if (w > 0) memcpy(dsgTarget + yy * dsgTW + d->x, d->pPixels + y * d->iWidth, w * 2);
  }
  return 1;
}

static bool dsgLoadImg(const char* name, uint16_t** out) {
  File f = LittleFS.open(String("/design/") + name + ".txt", "r");
  if (!f) return false;
  size_t n = f.size();
  if (n < 64 || n > 150000) { f.close(); return false; }
  char* txt = (char*)malloc(n + 1);
  if (!txt) { f.close(); return false; }
  size_t got = f.readBytes(txt, n); f.close(); txt[got] = 0;
  char* b64 = strstr(txt, "base64,");
  bool ok = false;
  if (b64) {
    b64 += 7;
    size_t blen = strlen(b64), cap = blen * 3 / 4 + 8, olen = 0;
    uint8_t* bin = (uint8_t*)malloc(cap);
    if (bin && mbedtls_base64_decode(bin, cap, &olen, (const unsigned char*)b64, blen) == 0) {
      if (!*out) *out = (uint16_t*)lcdAlloc(UI_W * UI_H * 2);
      if (*out) {
        memset(*out, 0, UI_W * UI_H * 2);
        dsgTarget = *out;
        if (dsgJpeg.openRAM(bin, (int)olen, dsgDraw)) {
          dsgJpeg.setPixelType(RGB565_LITTLE_ENDIAN);
          ok = dsgJpeg.decode(0, 0, 0) == 1;
          dsgJpeg.close();
        }
        dsgTarget = nullptr;
      }
    }
    free(bin);
  }
  free(txt);
  return ok;
}

// Glas über den Menüs: Der Designer schickt die Glasschicht (Filter, Rand, Lichtreflex, Kratzer) als Überlagerung "gl":
// 57600 Bildpunkte RGB565 (little endian), danach 57600 Deckkraftwerte. Die Stärke kommt aus "Filter im Menü" (menufx).
// AUSGESCHALTET (0.31.7): Das Glas über den Menüs machte die Uhr beim Wischen ruckelig (Rechenzeit je Bild und Display).
// Zum Wiedereinschalten (z. B. nach neuer Verkabelung): LCD_MENU_GLASS auf 1 setzen.
#define LCD_MENU_GLASS 0
static uint16_t* glRgb = nullptr;
static uint8_t*  glA = nullptr;
static uint32_t  glK = 0;                              // 0 = aus, 256 = volle Stärke

static void glLoad(uint32_t k) {
  glK = 0;
#if !LCD_MENU_GLASS
  return;
#endif
  if (!k) return;
  File f = LittleFS.open("/design/gl.txt", "r");
  if (!f) return;
  size_t n = f.size();
  const size_t NPX = (size_t)UI_W * UI_H;
  if (n < 1000 || n > 400000) { f.close(); return; }
  char* txt = (char*)lcdAlloc(n + 1);
  if (!txt) { f.close(); return; }
  size_t got = f.readBytes(txt, n); f.close(); txt[got] = 0;
  char* b64 = strstr(txt, "base64,");
  if (b64) {
    b64 += 7;
    size_t blen = strlen(b64), cap = blen * 3 / 4 + 8, olen = 0;
    uint8_t* bin = (uint8_t*)lcdAlloc(cap);
    if (bin && mbedtls_base64_decode(bin, cap, &olen, (const unsigned char*)b64, blen) == 0 && olen >= NPX * 3) {
      if (!glRgb) glRgb = (uint16_t*)lcdAlloc(NPX * 2);
      if (!glA) glA = (uint8_t*)lcdAlloc(NPX);
      if (glRgb && glA) { memcpy(glRgb, bin, NPX * 2); memcpy(glA, bin + NPX * 2, NPX); glK = k; }
    }
    if (bin) free(bin);
  }
  free(txt);
}

// Glas über ein fertiges Menübild legen (an Ort und Stelle)
static void lcdGlass(uint16_t* p) {
#if !LCD_MENU_GLASS
  return;
#endif
  if (!glK || !glRgb || !glA || !p) return;
  const int N = UI_W * UI_H;
  for (int i = 0; i < N; i++) {
    uint32_t a = (glA[i] * glK) >> 8;
    if (!a) continue;
    uint16_t s = glRgb[i], d = p[i];
    int dr = d >> 11, dg = (d >> 5) & 63, db = d & 31;
    int sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
    dr += ((sr - dr) * (int)a) >> 8; dg += ((sg - dg) * (int)a) >> 8; db += ((sb - db) * (int)a) >> 8;
    p[i] = (uint16_t)((dr << 11) | (dg << 5) | db);
  }
}

// Sprite (kleines JPEG beliebiger Größe) des kompakten Designs laden
struct CmpSpr { uint16_t* p = nullptr; int w = 0, h = 0; };
static bool dsgLoadSpr(const char* name, CmpSpr& sp) {
  File f = LittleFS.open(String("/design/") + name + ".txt", "r");
  if (!f) return false;
  size_t n = f.size();
  if (n < 64 || n > 100000) { f.close(); return false; }
  char* txt = (char*)malloc(n + 1);
  if (!txt) { f.close(); return false; }
  size_t got = f.readBytes(txt, n); f.close(); txt[got] = 0;
  char* b64 = strstr(txt, "base64,");
  bool ok = false;
  if (b64) {
    b64 += 7;
    size_t blen = strlen(b64), cap = blen * 3 / 4 + 8, olen = 0;
    uint8_t* bin = (uint8_t*)malloc(cap);
    if (bin && mbedtls_base64_decode(bin, cap, &olen, (const unsigned char*)b64, blen) == 0) {
      if (dsgJpeg.openRAM(bin, (int)olen, dsgDraw)) {
        int w = dsgJpeg.getWidth(), h = dsgJpeg.getHeight();
        if (w > 0 && h > 0 && w <= UI_W && h <= UI_H) {
          if (sp.p && (sp.w != w || sp.h != h)) { free(sp.p); sp.p = nullptr; }
          if (!sp.p) sp.p = (uint16_t*)lcdAlloc(w * h * 2);
          if (sp.p) {
            sp.w = w; sp.h = h;
            memset(sp.p, 0, w * h * 2);
            dsgTarget = sp.p; dsgTW = w; dsgTH = h;
            dsgJpeg.setPixelType(RGB565_LITTLE_ENDIAN);
            ok = dsgJpeg.decode(0, 0, 0) == 1;
            dsgTarget = nullptr; dsgTW = UI_W; dsgTH = UI_H;
          }
        }
        dsgJpeg.close();
      }
    }
    free(bin);
  }
  free(txt);
  return ok;
}

static float dsgNum(const String& t, const char* key, float def) {
  int i = t.indexOf(key);
  return i < 0 ? def : t.substring(i + strlen(key)).toFloat();
}

// ---- Analoguhr: Zifferblatt-Bild (dial) plus Zeiger, die die Uhr selbst zeichnet ----
static bool dsgAnalog = false;
static AnParams dsgAn;
static uint8_t dsgSlot[LCD_COUNT];                     // Belegung der Plätze: 0 aus, 1 Uhr, 2 Entität, 3 Wetter, 4 Einkaufsliste, 5 Müll
static String dsgSlotE[LCD_COUNT], dsgSlotF[LCD_COUNT];   // Entität und Ausblende-Wörter je Platz
static uint8_t dsgKind = 0;                            // 0 Ziffern-Design, 1 Analog, 2 Digital kompakt
static CmpSpr dsgSpr[11];                              // c0 bis c9, cc
struct CmpPos { uint8_t key; float x, y; };
static CmpPos dsgCmpL[5]; static int dsgCmpN = 0; static bool dsgLead = true;
static int dsgClockSlot = LCD_CENTER;

static String dsgStr(const String& t, const char* key, const char* def) {
  String k = String("\"") + key + "\":\"";
  int i = t.indexOf(k);
  if (i < 0) return def;
  i += k.length();
  int j = t.indexOf('"', i);
  return j < 0 ? String(def) : t.substring(i, j);
}
static uint32_t dsgColor(const String& t, const char* key, uint32_t def) {
  String v = dsgStr(t, key, "");
  if (v.length() == 7 && v[0] == '#') return (uint32_t)strtoul(v.c_str() + 1, nullptr, 16);
  return def;
}
static void dsgAnalogParams(const String& t) {
  AnParams a;
  a.hl = dsgNum(t, "\"hl\":", a.hl); a.hw = dsgNum(t, "\"hw\":", a.hw);
  a.ml = dsgNum(t, "\"ml\":", a.ml); a.mw = dsgNum(t, "\"mw\":", a.mw);
  a.glowSize = dsgNum(t, "\"glowSize\":", a.glowSize); a.glowStr = dsgNum(t, "\"glowStr\":", a.glowStr);
  a.sec = dsgStr(t, "sec", "1") == "1"; a.secd = dsgStr(t, "secd", "0") == "1";
  a.print = dsgStr(t, "dstyle", "") == "print";
  String hs = dsgStr(t, "hstyle", "line"); a.hstyle = hs == "sword" ? 's' : hs == "baton" ? 'b' : 'l';
  String ds = dsgStr(t, "dsub", "none"); a.dsub = ds == "tri" ? 1 : ds == "hands" ? 2 : 0;
  String dd = dsgStr(t, "ddate", "none"); a.ddate = dd == "3" ? 3 : dd == "6" ? 6 : 0;
  a.core = dsgColor(t, "core", a.core); a.glow = dsgColor(t, "glow", a.glow); a.secc = dsgColor(t, "secc", a.secc);
  dsgAn = a;
  // Belegung der fünf Plätze: "slots":[{"t":"ent",...},...]
  for (int i = 0; i < LCD_COUNT; i++) { dsgSlot[i] = 0; dsgSlotE[i] = ""; dsgSlotF[i] = ""; }
  dsgClockSlot = LCD_CENTER;
  int p = t.indexOf("\"slots\":[");
  bool any = false;
  if (p >= 0) {
    for (int i = 0; i < LCD_COUNT; i++) {
      int a = t.indexOf('{', p), b = a < 0 ? -1 : t.indexOf('}', a);
      if (a < 0 || b < 0) break;
      String o = t.substring(a, b);
      String ty = dsgStr(o, "t", "off");
      dsgSlot[i] = ty == "clock" ? 1 : ty == "ent" ? 2 : ty == "weather" ? 3 : ty == "todo" ? 4 : ty == "waste" ? 5 : 0;
      dsgSlotE[i] = dsgStr(o, "e", ""); dsgSlotF[i] = dsgStr(o, "f", "");
      p = b;
      any = true;
    }
  }
  if (any) {
    bool found = false;
    for (int i = 0; i < LCD_COUNT; i++) if (dsgSlot[i] == 1) { dsgClockSlot = i; found = true; break; }
    if (!found) { dsgSlot[LCD_CENTER] = 1; dsgClockSlot = LCD_CENTER; }
  } else dsgSlot[LCD_CENTER] = 1;
}

static void dsgLoad() {
  lcdDesignDirty = false;
  dsgOk = false;
  dsgAnalog = false; dsgKind = 0;
  glK = 0;
  File f = LittleFS.open("/design/theme.txt", "r");
  if (!f) { uiSetTint(0, 1); uiMakeBackdrop(); return; }
  String t = f.readString(); f.close();
  uiSetTint(dsgNum(t, "\"rot\":", 0), dsgNum(t, "\"sat\":", 1));     // Menüfarben wie im Designer
  uiMakeBackdrop();
  dsgH12 = t.indexOf("\"hfmt\":\"12\"") >= 0;
  { float mf = dsgNum(t, "\"menufx\":", 100); if (mf < 0) mf = 0; if (mf > 100) mf = 100; glLoad((uint32_t)(mf * 2.56f + 0.5f)); }   // Glas auf den Menüs
  if (t.indexOf("\"ctype\":\"compact\"") >= 0) {          // Digital kompakt: Sprites je Ziffer, an den Plätzen aus dem Layout des Designers addiert
    static const char* const kC[11] = { "c0", "c1", "c2", "c3", "c4", "c5", "c6", "c7", "c8", "c9", "cc" };
    bool ok = dsgLoadImg("off", &dsgImg[10]);
    for (int i = 0; i < 11; i++) { bool g = dsgLoadSpr(kC[i], dsgSpr[i]); ok = ok && g; if (!g) Serial.printf("Design: %s fehlt\n", kC[i]); }
    dsgAnalogParams(t);                                  // Plätze der Anzeigen (Uhr, Entitäten, Kacheln)
    dsgCmpN = 0;
    int p = t.indexOf("\"L\":[");
    if (p >= 0) {
      p += 5;
      while (dsgCmpN < 5) {
        int q = t.indexOf("[\"", p); if (q < 0) break;
        int q2 = t.indexOf('"', q + 2); if (q2 < 0) break;
        String k = t.substring(q + 2, q2);
        int c1 = t.indexOf(',', q2), c2 = c1 < 0 ? -1 : t.indexOf(',', c1 + 1); if (c2 < 0) break;
        CmpPos& e = dsgCmpL[dsgCmpN++];
        e.key = k == "cc" ? 10 : (k.length() > 1 ? k[1] - '0' : 0); e.x = t.substring(c1 + 1).toFloat(); e.y = t.substring(c2 + 1).toFloat();
        p = c2 + 1;
      }
    }
    dsgLead = dsgStr(t, "lead", "1") != "0";
    dsgKind = 2; dsgOk = ok && dsgCmpN > 0;
    Serial.printf("Design (kompakt) geladen: %s, Uhr auf Platz %d\n", dsgOk ? "ok" : "unvollständig", dsgClockSlot + 1);
    return;
  }
  if (t.indexOf("\"ctype\":\"analog\"") >= 0) {          // Analoguhr: Zifferblatt + Aus-Bild laden, Zeiger werden selbst gezeichnet
    bool ok = dsgLoadImg("dial", &dsgImg[0]);
    ok = dsgLoadImg("off", &dsgImg[10]) && ok;
    dsgAnalogParams(t);
    dsgAnalog = ok; dsgKind = 1; dsgOk = ok;
    Serial.printf("Design (analog) geladen: %s, Uhr auf Platz %d\n", ok ? "ok" : "unvollständig", dsgClockSlot + 1);
    return;
  }
  bool all = true;
  for (int i = 0; i < 13; i++) { bool ok = dsgLoadImg(kDsgNames[i], &dsgImg[i]); all = all && ok; if (!ok) Serial.printf("Design: %s fehlt\n", kDsgNames[i]); }
  dsgOk = all;
  Serial.printf("Design geladen: %s\n", dsgOk ? "ok" : "unvollständig");
}

// vom Webserver aufrufen, wenn der Designer ein neues Design gespeichert oder zurückgesetzt hat
inline void lcdDesignChanged() { lcdDesignDirty = true; lcdDesignAt = millis(); }

// ---------------- Anzeige ----------------
static uint32_t lcdSig[LCD_COUNT];                     // Inhalt, der gerade auf dem Display steht (0 = unbekannt)
static UiHits   lcdHits;                               // Tippzonen der Mitte (Raum- und Geräteansicht)
static uint32_t lcdNoteUntil = 0;
static uint32_t lcdNextPoll = 0;
static uint32_t lcdLastPoll = 0;
static uint32_t lcdTouchAt = 0;                        // letzter Fingerkontakt
static uint8_t  tpLastG = 0, tpPrevF = 0, tpPrevEv = 0;
static bool     tpArmed = false;                       // seit der letzten Geste hat ein neuer Fingerkontakt begonnen

// Einstellungen und Messwerte der Wisch-Animation (abrufbar und umschaltbar unter /api/lcdopt)
static bool     lcdHwScroll = false;                    // senkrecht: Bildlauf des Displaycontrollers nutzen
static uint8_t  lcdVsMode = 0;                         // 0: Bereich 0/240/0, 1: 0/240/80 (falls der Controller 320 Zeilen erwartet)
static bool     lcdVInv = false;                       // Richtung hoch/runter für die Etagen umkehren
static bool     lcdQ12 = true;                         // beim Wischen 12 Bit Farbtiefe (sonst 16 Bit); es gehen nur geänderte Bildbänder raus
static bool     lcdQ12On = false;                      // die Displays stehen gerade auf 12 Bit
static uint8_t  lcdUpg = 0;                            // Displays, die nach dem Wischen noch in voller Farbtiefe nachgeschickt werden
static uint32_t lcdRenderUs = 0, lcdPushUs = 0, lcdFrameMs = 0, lcdVStepMs = 0, lcdFrameBytes = 0, lcdDiffUs = 0;
#define LCD_BAND 8
alignas(4) static uint8_t lcdBandBuf[UI_W * LCD_BAND * 2 + 8];

static void lcdSetFmt(bool q12);
static inline void lcdFmt16One(int i);
static void lcdFmt16All();
static inline void lcdPushFb(int i) {
  uint32_t t0 = micros();
  if (lcdQ12On) lcdSetFmt(false);   // volle Bilder nie im 12-Bit-Modus senden (sonst falsche Farben)
  lcdFmt16One(i);
  lcd[i]->draw16bitRGBBitmap(0, 0, uiF[i].p, UI_W, UI_H);
  lcdUpg &= ~(1u << i);
  lcdPushUs = micros() - t0;
}

// Farbtiefe der Displays umschalten (COLMOD 0x3A: 0x03 = 12 Bit, 0x05 = 16 Bit)
static void lcdSetFmt(bool q12) {
  if (q12 == lcdQ12On) return;
  for (int i = 0; i < LCD_COUNT; i++) { Arduino_DataBus* b = lcdBus[i]; b->beginWrite(); b->writeC8D8(0x3A, q12 ? 0x03 : 0x05); b->endWrite(); }
  lcdQ12On = q12;
}
// 16 Bit Farbtiefe fuer ein Display (alle) ausdruecklich setzen, unabhaengig vom Merker lcdQ12On: ging ein Umschalten auf dem Bus verloren,
// stuende ein Display sonst in 12 Bit und volle Bilder kaemen mit falschen Farben an
static inline void lcdFmt16One(int i) { Arduino_DataBus* b = lcdBus[i]; b->beginWrite(); b->writeC8D8(0x3A, 0x05); b->endWrite(); }
static void lcdFmt16All() { for (int i = 0; i < LCD_COUNT; i++) lcdFmt16One(i); }

// Bild nx auf Display i bringen, das gerade cu zeigt: nur die Bänder (8 Zeilen) senden, in denen sich etwas ändert, und
// darin nur die Spalten von der ersten bis zur letzten Änderung. Bei 12 Bit zählen nur die oberen 4 Bit je Farbe als Änderung.
static uint32_t lcdPushDiff(int i, const uint16_t* nx, const uint16_t* cu, bool q12) {
  Arduino_DataBus* b = lcdBus[i];
  const uint16_t mask = q12 ? 0xF79E : 0xFFFF;
  uint32_t sent = 0;
  b->beginWrite();
  b->writeC8D8(0x3A, q12 ? 0x03 : 0x05);                 // Farbtiefe jedes Mal ausdruecklich setzen
  for (int y0 = 0; y0 < UI_H; y0 += LCD_BAND) {
    int rows = UI_H - y0 < LCD_BAND ? UI_H - y0 : LCD_BAND;
    int x0 = UI_W, x1 = -1;
    for (int r = 0; r < rows; r++) {
      const uint16_t* a = nx + (size_t)(y0 + r) * UI_W;
      const uint16_t* c = cu + (size_t)(y0 + r) * UI_W;
      int lo = 0;
      while (lo < UI_W && ((a[lo] ^ c[lo]) & mask) == 0) lo++;
      if (lo == UI_W) continue;
      int hi = UI_W - 1;
      while (((a[hi] ^ c[hi]) & mask) == 0) hi--;
      if (lo < x0) x0 = lo;
      if (hi > x1) x1 = hi;
    }
    if (x1 < 0) continue;
    if (q12) { x0 &= ~1; x1 |= 1; }
    int w = x1 - x0 + 1;
    b->writeC8D16D16(0x2A, (uint16_t)x0, (uint16_t)x1);
    b->writeC8D16D16(0x2B, (uint16_t)y0, (uint16_t)(y0 + rows - 1));
    b->writeCommand(0x2C);
    if (q12) {
      uint8_t* o = lcdBandBuf;
      for (int r = 0; r < rows; r++) {
        const uint16_t* a = nx + (size_t)(y0 + r) * UI_W + x0;
        for (int x = 0; x < w; x += 2) {
          uint16_t p1 = a[x], p2 = a[x + 1];
          *o++ = (uint8_t)(((p1 >> 8) & 0xF0) | ((p1 >> 7) & 0x0F));            // R1 G1
          *o++ = (uint8_t)(((p1 << 3) & 0xF0) | (p2 >> 12));                      // B1 R2
          *o++ = (uint8_t)(((p2 >> 3) & 0xF0) | ((p2 >> 1) & 0x0F));            // G2 B2
        }
      }
      uint32_t n = (uint32_t)(o - lcdBandBuf);
      b->writeBytes(lcdBandBuf, n);
      sent += n;
    } else {
      uint16_t* o = (uint16_t*)lcdBandBuf;
      for (int r = 0; r < rows; r++) { memcpy(o, nx + (size_t)(y0 + r) * UI_W + x0, (size_t)w * 2); o += w; }
      b->writePixels((uint16_t*)lcdBandBuf, (uint32_t)(w * rows));
      sent += (uint32_t)(w * rows * 2);
    }
  }
  b->endWrite();
  lcdTft[i]->forgetWindow();
  return sent;
}

static uint32_t lcdHs(uint32_t h, const char* s) { while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static uint32_t lcdHi(uint32_t h, int32_t v) { h ^= (uint32_t)v; h *= 16777619u; return h ^ (h >> 15); }
static uint32_t lcdHashRoom(const UiRoomFace& r, int off) {
  uint32_t h = 2166136261u;
  h = lcdHs(h, r.floor); h = lcdHs(h, r.room); h = lcdHs(h, r.sub);
  h = lcdHi(h, r.nFloors); h = lcdHi(h, r.iFloor); h = lcdHi(h, r.nRooms); h = lcdHi(h, r.iRoom); h = lcdHi(h, off);
  return h | 0x80000000u;
}
static uint32_t lcdHashDev(const UiDevFace& d, int off, bool confirm) {
  uint32_t h = 2166136261u;
  h = lcdHs(h, d.title); h = lcdHs(h, d.big); h = lcdHs(h, d.small); h = lcdHs(h, d.sub); h = lcdHs(h, d.pill); h = lcdHs(h, d.mlabel); h = lcdHi(h, d.mdir);
  h = lcdHi(h, d.wheel); h = lcdHi(h, (int32_t)(d.whue * 10)); h = lcdHi(h, (int32_t)(d.wsat * 10)); h = lcdHi(h, d.wpick);
  h = lcdHi(h, (int32_t)(d.arc * 1000)); h = lcdHi(h, (int32_t)(d.bigCqw * 10)); h = lcdHi(h, d.pm); h = lcdHi(h, d.unav); h = lcdHi(h, d.knob);
  h = lcdHi(h, d.nOpts); h = lcdHi(h, d.iOpt); h = lcdHi(h, off); h = lcdHi(h, confirm);
  return h | 0x80000000u;
}
static inline void lcdCopy(char* dst, size_t n, const String& s) { strncpy(dst, s.c_str(), n - 1); dst[n - 1] = 0; }

// Ansicht eines Raums
static void lcdRoomFace(UiRoomFace& r, int fi, int ri) {
  memset(&r, 0, sizeof r);
  NFloor& f = nHome[fi]; NRoom& rm = f.rooms[ri];
  lcdCopy(r.floor, sizeof r.floor, f.name);
  lcdCopy(r.room, sizeof r.room, rm.name);
  lcdCopy(r.sub, sizeof r.sub, nRoomSummary(rm));
  r.nFloors = (int)nHome.size(); r.iFloor = fi; r.nRooms = (int)f.rooms.size(); r.iRoom = ri;
}

// Ansicht eines Geräts (gleiche Regeln wie centerHTML() der virtuellen Uhr)
static void lcdDevFace(UiDevFace& d, const NOpt& o, int n, int i) {
  memset(&d, 0, sizeof d);
  d.bigCqw = 25; d.bigTop = 35; d.subTop = 66; d.arc = -1;
  d.nOpts = n; d.iOpt = i;
  lcdCopy(d.title, sizeof d.title, o.name);
  if (o.unav && o.t != NT_CAMERA) {
    strcpy(d.big, "Offline"); d.bigCqw = 15; d.bigTop = 40;
    strcpy(d.sub, LT("Gerät nicht erreichbar","Device unreachable")); d.subTop = 62; d.unav = true;
    return;
  }
  switch (o.t) {
    case NT_LIGHT:
      if (nColMode(o)) { d.wheel = true; d.whue = o.hue; d.wsat = o.sat; d.wpick = o.pick; break; }   // Farbkreis über das ganze Display
      d.knob = true; d.pm = true;
      if (nCtMode(o)) {                                  // Farbtemperatur: Ring und Zahl in Kelvin
        float fr = (o.ct - o.ctmin) / (float)(o.ctmax - o.ctmin); d.arc = fr < 0 ? 0 : fr > 1 ? 1 : fr;
        lcdCopy(d.big, sizeof d.big, String(o.ct)); strcpy(d.small, " K"); d.bigCqw = 19; d.bigTop = 38;
      } else {
        d.arc = o.on ? o.bri / 100.0f : 0;
        if (o.on) { lcdCopy(d.big, sizeof d.big, String(o.bri)); strcpy(d.small, "%"); } else strcpy(d.big, LT("Aus","Off"));
      }
      { uint8_t nx = nNextMode(o);                       // Umschalter zeigt den nächsten Modus
        if (nx != o.cm) { strcpy(d.mlabel, nx == 0 ? LT("Helligkeit","Brightness") : nx == 1 ? LT("Farbtemperatur","Color temp.") : LT("Farbe","Color")); d.mdir = nx == 0 ? -1 : 1; } }
      strcpy(d.pill, o.on ? LT("Ausschalten","Switch off") : LT("Einschalten","Switch on"));
      break;
    case NT_ONOFF:
      d.arc = o.on ? 1 : 0;
      strcpy(d.big, o.on ? LT("An","On") : LT("Aus","Off"));
      if (o.pe.length() && o.pwOk) lcdCopy(d.sub, sizeof d.sub, nPowerText(o));
      strcpy(d.pill, o.on ? LT("Ausschalten","Switch off") : LT("Einschalten","Switch on"));
      break;
    case NT_CLIMATE:
      d.arc = (o.set - 5) / 25.0f; d.knob = true; d.pm = true;
      lcdCopy(d.big, sizeof d.big, nFmt(o.set)); strcpy(d.small, "°");
      lcdCopy(d.sub, sizeof d.sub, String(LT("Raum ","Room ")) + nFmt(o.cur) + " °C");
      break;
    case NT_CAMERA:
      strcpy(d.big, "Live"); d.bigCqw = 19; d.bigTop = 40;
      strcpy(d.sub, LT("Bild folgt","Image soon")); d.subTop = 62;
      break;
    case NT_SENSOR:
      if (o.unit == "°C" || o.unit == "%") {
        bool pct = o.unit == "%"; float mn, mx;
        if (pct) { mn = 0; mx = 100; } else if (o.v < 5 || o.v > 30) { mn = -20; mx = 40; } else { mn = 5; mx = 30; }
        d.arc = (o.v - mn) / (mx - mn);
        lcdCopy(d.big, sizeof d.big, nFmt(o.v, pct ? 0 : 1)); strcpy(d.small, pct ? "%" : "°");
        strcpy(d.sub, pct ? LT("Luftfeuchtigkeit","Humidity") : LT("Grad Celsius","Degrees C"));
      } else {
        lcdCopy(d.big, sizeof d.big, nFmt(o.v, 2) + (o.unit.length() ? " " + o.unit : String("")));
        d.bigCqw = 16; d.bigTop = 40;
      }
      break;
    default:
      lcdCopy(d.big, sizeof d.big, o.contact ? nContactWord(o) : nWord(o.text));
      d.bigCqw = 16; d.bigTop = 40;
  }
}

// Bild einer Röhre (Ziffer, Doppelpunkt, aus) direkt aus dem Zwischenspeicher aufs Display
static void lcdShowImg(int i, int idx, uint32_t sig) {
  if (lcdSig[i] == sig) return;
  uint32_t oldSig = lcdSig[i];
  lcdSig[i] = sig;
  uint16_t* im = (idx >= 0 && idx < 13) ? dsgImg[idx] : nullptr;
  if (lcdQ12On) lcdSetFmt(false);   // volle Bilder nie im 12-Bit-Modus senden (sonst falsche Farben)
  // Doppelpunkt-Wechsel in der Mitte: nur die geänderten Bildbänder senden statt des ganzen Bildes (weniger Flackern auf hellen Designs)
  if (i == LCD_CENTER && im && (idx == 11 || idx == 12) && ((oldSig == 0x30B && idx == 12) || (oldSig == 0x30C && idx == 11)) && dsgImg[idx == 11 ? 12 : 11]) {
    lcdPushDiff(i, im, dsgImg[idx == 11 ? 12 : 11], false);
    return;
  }
  lcdFmt16One(i);
  if (im) lcd[i]->draw16bitRGBBitmap(0, 0, im, UI_W, UI_H);
  else lcd[i]->fillScreen(LCD_BLACK);
}
// Ersatz, solange kein Design auf der Uhr liegt: Ziffer in der Menüfarbe
static void lcdShowChar(int i, char ch, uint32_t sig) {
  if (lcdSig[i] == sig) return;
  lcdSig[i] = sig;
  if (!lcdUiOk) { lcd[i]->fillScreen(LCD_BLACK); return; }
  UiFb& f = uiF[i]; f.amul = 255;
  memset(f.p, 0, UI_W * UI_H * 2);
  char s[2] = { ch, 0 };
  if (ch != ' ') uiText(f, UI_FONT_LIGHT, s, 120, 30, 150, uiCol(UI_C_BIG), 255, 1.0f, uiCol(0xff7814), 160, 7);
  lcdPushFb(i);
}

static void lcdNote(const char* a, const char* b) {
  if (!lcdUiOk) return;
  UiFb& f = uiF[LCD_CENTER]; f.amul = 255;
  uiBackdrop(f);
  uiText(f, UI_FONT_REG, a, 120, 84, 8.5f * UI_CQ, uiCol(UI_C_TTL), 255, 1.1f);
  uiText(f, UI_FONT_REG, b, 120, 116, 7.5f * UI_CQ, uiCol(UI_C_SUB), 255, 1.15f);
  lcdPushFb(LCD_CENTER);
  lcdSig[LCD_CENTER] = 0x400; lcdNoteUntil = millis() + 3000;
}

static void lcdRefreshStep();

// Analoguhr auf Display i: Zifferblatt kopieren, Zeiger darüberzeichnen, nur geänderte Bildbänder senden
static void lcdShowAnalog(int i, const struct tm& tm) {
  uint32_t sig = 0x50000u | (uint32_t)(tm.tm_min * 60 + tm.tm_sec);
  if (lcdSig[i] == sig) return;
  bool prevAn = (lcdSig[i] & 0xF0000u) == 0x50000u;
  lcdSig[i] = sig;
  if (!dsgImg[0] || !lcdNxt[i] || !uiF[i].p) return;
  memcpy(lcdNxt[i], dsgImg[0], UI_W * UI_H * 2);
  UiFb fb; fb.p = lcdNxt[i]; fb.amul = 255;
  anDrawHands(fb, dsgAn, tm.tm_hour, tm.tm_min, tm.tm_sec, tm.tm_mday);
  if (lcdQ12On) lcdSetFmt(false);
  lcdFmt16One(i);
  if (prevAn) lcdPushDiff(i, lcdNxt[i], uiF[i].p, false);
  else lcd[i]->draw16bitRGBBitmap(0, 0, lcdNxt[i], UI_W, UI_H);
  uint16_t* t = uiF[i].p; uiF[i].p = lcdNxt[i]; lcdNxt[i] = t;       // das gesendete Bild ist jetzt das, was dasteht
}

// Digital kompakt: Sprites additiv auf Schwarz (wie composeCompact in der virtuellen Uhr)
static inline uint16_t lcdAdd565(uint16_t a, uint16_t b) {
  uint32_t r = (a >> 11) + (b >> 11), g = ((a >> 5) & 63) + ((b >> 5) & 63), bl = (a & 31) + (b & 31);
  if (r > 31) r = 31;
  if (g > 63) g = 63;
  if (bl > 31) bl = 31;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}
static void lcdShowCompact(int i, const struct tm& tm) {
  uint32_t sig = 0x60000u | (uint32_t)(tm.tm_hour * 120 + tm.tm_min * 2 + (tm.tm_sec & 1));
  if (lcdSig[i] == sig) return;
  bool prev = (lcdSig[i] & 0xF0000u) == 0x60000u;
  lcdSig[i] = sig;
  if (!lcdNxt[i] || !uiF[i].p) return;
  int h = tm.tm_hour;
  if (dsgH12) { h %= 12; if (h == 0) h = 12; }
  int dg[4] = { h / 10, h % 10, tm.tm_min / 10, tm.tm_min % 10 };
  if (dsgImg[10]) memcpy(lcdNxt[i], dsgImg[10], UI_W * UI_H * 2);      // Untergrund: das Aus-Bild (mit eingebranntem Glas), die Ziffern kommen additiv darauf
  else memset(lcdNxt[i], 0, UI_W * UI_H * 2);
  for (int k = 0; k < dsgCmpN; k++) {
    const CmpPos& e = dsgCmpL[k];
    int key;
    if (e.key == 10) { if (tm.tm_sec & 1) continue; key = 10; }
    else {
      int di = e.key; if (di > 3) continue;
      if (di == 0 && dg[0] == 0 && !dsgLead) continue;
      key = dg[di];
    }
    // key im Layout: e.key ist die Ziffer-Position (0..3) für Ziffern, 10 für den Doppelpunkt
    const CmpSpr& sp = dsgSpr[key];
    if (!sp.p) continue;
    int x0 = (int)lroundf(e.x - sp.w / 2.0f), y0 = (int)lroundf(e.y - sp.h / 2.0f);
    for (int y = 0; y < sp.h; y++) {
      int yy = y0 + y; if ((unsigned)yy >= UI_H) continue;
      for (int x = 0; x < sp.w; x++) {
        int xx = x0 + x; if ((unsigned)xx >= UI_W) continue;
        uint16_t v = sp.p[y * sp.w + x]; if (!v) continue;
        lcdNxt[i][yy * UI_W + xx] = lcdAdd565(lcdNxt[i][yy * UI_W + xx], v);
      }
    }
  }
  if (lcdQ12On) lcdSetFmt(false);
  lcdFmt16One(i);
  if (prev) lcdPushDiff(i, lcdNxt[i], uiF[i].p, false);
  else lcd[i]->draw16bitRGBBitmap(0, 0, lcdNxt[i], UI_W, UI_H);
  uint16_t* t = uiF[i].p; uiF[i].p = lcdNxt[i]; lcdNxt[i] = t;
}

static void lcdShowSlot(int i, const struct tm& tm);
static void lcdPinSync();
static void lcdSlotPoll();

static void lcdRenderClock(const char* fw) {
  lcdRefreshStep();
  lcdPinSync();                                         // auch bei der normalen Uhr: setzt nPin zurück
  time_t now; time(&now);
  struct tm tm; localtime_r(&now, &tm);
  bool have = tm.tm_year > 116;
  int o = 0;
  if (!have) {                                          // noch keine Zeit: Röhren aus, Status in der Mitte
    for (int i = 0; i < LCD_COUNT; i++) {
      if (i == LCD_CENTER) continue;
      if (dsgOk) lcdShowImg(i, 10, 0x100); else lcdShowChar(i, ' ', 0x100);
    }
    if (lcdSig[LCD_CENTER] != 0x200) { lcdSig[LCD_CENTER] = 0x200; lcd[LCD_CENTER]->fillScreen(LCD_BLACK); lcdStatusDirty = true; }
    if (lcdStatusDirty) { lcdStatusDirty = false; lcdDrawCenter(fw); }
    return;
  }
  if (dsgKind != 0 && dsgOk) {                           // Analog oder Digital kompakt: Uhr auf ihrem Platz, die anderen Plätze nach Belegung
    lcdSlotPoll();
    for (int i = 0; i < LCD_COUNT; i++) {
      if (i == LCD_CENTER && lcdSig[i] == 0x400 && millis() < lcdNoteUntil) continue;   // Hinweis noch sichtbar
      if (i == dsgClockSlot) { if (dsgKind == 1) lcdShowAnalog(i, tm); else lcdShowCompact(i, tm); }
      else lcdShowSlot(i, tm);
    }
    return;
  }
  int h = tm.tm_hour;
  if (dsgH12) { h %= 12; if (h == 0) h = 12; }
  int dg[4] = { h / 10, h % 10, tm.tm_min / 10, tm.tm_min % 10 };
  for (int i = 0; i < LCD_COUNT; i++) {
    if (i == LCD_CENTER) continue;
    if (dsgOk) lcdShowImg(i, dg[o], 0x300 + dg[o]); else lcdShowChar(i, (char)('0' + dg[o]), 0x300 + dg[o]);
    o++;
  }
  if (lcdSig[LCD_CENTER] == 0x400 && millis() < lcdNoteUntil) return;     // Hinweis noch sichtbar
  bool on = (tm.tm_sec % 2) == 0;                       // Doppelpunkt blinkt im Sekundentakt
  if (dsgOk) lcdShowImg(LCD_CENTER, on ? 11 : 12, on ? 0x30B : 0x30C);
  else lcdShowChar(LCD_CENTER, on ? ':' : ' ', on ? 0x30B : 0x30C);
}

// ---------------- Karten ----------------
// Jede Ansicht (Raum oder Gerät) wird einmal ohne Zubehör und ohne Abdunklung in einen Kartenspeicher gezeichnet.
// Daraus entstehen die ruhenden Displays (abgedunkelt je nach Abstand zur Mitte) wie auch alle Zwischenbilder beim Wischen.
// Eine Szene hält sieben Karten: die fünf sichtbaren und je eine daneben (Platz -3 bis +3 um die Mitte).
struct LcdFace { uint8_t kind = 0; uint32_t sig = 0x500; UiRoomFace rf; UiDevFace df; };   // kind 0 leer, 1 Raum, 2 Gerät

static void lcdFaceOf(LcdFace& F, int mode, int fl, int room, int opt, int s) {
  F.kind = 0; F.sig = 0x500;
  if (nHome.empty() || fl < 0 || fl >= (int)nHome.size()) return;
  NFloor& f = nHome[fl];
  if (room < 0 || room >= (int)f.rooms.size()) return;
  if (mode == 1) {
    int idx = room + s;
    if (idx < 0 || idx >= (int)f.rooms.size()) return;
    lcdRoomFace(F.rf, fl, idx); F.sig = lcdHashRoom(F.rf, 0); F.kind = 1;
  } else if (mode == 2) {
    NRoom& rm = f.rooms[room]; int cnt = (int)rm.opts.size(), idx = opt + s;
    if (idx < 0 || idx >= cnt) return;
    lcdDevFace(F.df, rm.opts[idx], cnt, idx); F.sig = lcdHashDev(F.df, 0, false); F.kind = 2;
  }
}

static void lcdSceneSet(LcdScene& S, int mode, int fl, int room, int opt) { S.mode = mode; S.fl = fl; S.room = room; S.opt = opt; }

// Karte holen; bei Bedarf neu zeichnen. Freie Randplätze liefern das Zifferblatt-Hintergrundbild (ohne Design: nullptr = schwarz).
static const uint16_t* lcdCardGet(LcdScene& S, int s, const LcdFace& F) {
  LcdCard& c = S.c[s + 3];
  if (F.kind == 0) {                                    // freier Platz am Rand: Hintergrund des Zifferblatts (Bild „aus“) statt schwarz
    c.sig = F.sig;
    return (s != 0 && dsgOk) ? dsgImg[10] : nullptr;
  }
  if (c.sig != F.sig) {
    uint32_t t0 = micros();
    UiFb fb; fb.p = c.p; fb.amul = 255;
    if (F.kind == 1) uiDrawRoomBody(fb, F.rf); else uiDrawDevBody(fb, F.df);
    c.sig = F.sig;
    lcdRenderUs = micros() - t0;
  }
  return c.p;
}
static const uint16_t* lcdSlot(LcdScene& S, int s) {
  LcdFace F; lcdFaceOf(F, S.mode, S.fl, S.room, S.opt, s);
  return lcdCardGet(S, s, F);
}
static bool lcdHasSlot(LcdScene& S, int s) { LcdFace F; lcdFaceOf(F, S.mode, S.fl, S.room, S.opt, s); return F.kind != 0; }

// Nach einem Wisch rückt das Band um einen Platz weiter; die Karten ziehen mit, nur der freie Randplatz ist neu
static void lcdSceneRotate(LcdScene& S, int dir) {
  LcdCard t;
  if (dir > 0) { t = S.c[0]; for (int k = 0; k < LCD_NSLOT - 1; k++) S.c[k] = S.c[k + 1]; S.c[LCD_NSLOT - 1] = t; S.c[LCD_NSLOT - 1].sig = 0; }
  else if (dir < 0) { t = S.c[LCD_NSLOT - 1]; for (int k = LCD_NSLOT - 1; k > 0; k--) S.c[k] = S.c[k - 1]; S.c[0] = t; S.c[0].sig = 0; }
}

static inline uint32_t lcdRestA32(int off) { return uiDimA32((float)off); }        // Deckkraft in Ruhe: 32 / 22 / 16 (von 32)

// Kennung dessen, was ein Display in Ruhe zeigt (Karte + Abstand zur Mitte)
static uint32_t lcdDispSig(uint32_t cardSig, int i, bool confirm) {
  int off = i - LCD_CENTER; if (off < 0) off = -off;
  return lcdHi(cardSig, 100 + off + (confirm ? 50 : 0)) | 0x80000000u;
}

// Mitte in Ruhe: Karte plus Zubehör (Punkte, Knöpfe, Anfasser); erzeugt die Tippzonen
static void lcdComposeCentre(uint16_t* out, const uint16_t* card, const LcdFace& F, UiHits* hits) {
  if (card) memcpy(out, card, (size_t)UI_W * UI_H * 2); else memset(out, 0, (size_t)UI_W * UI_H * 2);
  UiFb fb; fb.p = out; fb.amul = 255;
  if (hits) hits->n = 0;
  if (F.kind == 1) uiDrawRoomChrome(fb, F.rf, hits);
  else if (F.kind == 2) uiDrawDevChrome(fb, F.df, hits);
}

static bool     tpDrag = false;                        // Anfasser wird gerade gezogen
static bool     lcdDiffOk = false;                     // Mitte steht genau so da, wie uiF[LCD_CENTER] sie hält: beim Ziehen reicht dann das Geänderte
static uint32_t lcdDragUs = 0, lcdDragBytes = 0;       // Messwerte: letztes Anfasser-Bild (Zusammensetzen plus Senden) und gesendete Bytes

static void lcdRenderMenu() {
  if (!lcdUiOk || nHome.empty()) return;
  if (!tpDrag) lcdDiffOk = false;                       // jeder Zug beginnt mit einem vollen Bild
  if (nS.mode != 1 && nS.mode != 2) return;
  if (nS.fl < 0 || nS.fl >= (int)nHome.size()) return;
  if (nS.room < 0 || nS.room >= (int)nHome[nS.fl].rooms.size()) return;
  LcdScene& S = lcdScA;
  lcdSceneSet(S, nS.mode, nS.fl, nS.room, nS.opt);
  static const int8_t order[LCD_COUNT] = { 2, 1, 3, 0, 4 };                       // Mitte zuerst
  for (int k = 0; k < LCD_COUNT; k++) {
    int i = order[k], off = i - LCD_CENTER;
    LcdFace F; lcdFaceOf(F, S.mode, S.fl, S.room, S.opt, off);
    bool confirm = (off == 0 && S.mode == 2 && nS.confirm);
    uint32_t sig = lcdDispSig(F.sig, i, confirm);
    if (lcdSig[i] == sig) continue;
    if (confirm) {
      UiFb fb; fb.p = uiF[i].p; fb.amul = 255;
      lcdHits.n = 0;
      uiDrawConfirm(fb, F.df.title, false, &lcdHits);
      lcdGlass(uiF[i].p);
    } else {
      const uint16_t* card = lcdCardGet(S, off, F);
      if (i == LCD_CENTER && tpDrag && lcdDiffOk) {      // Anfasser wird gezogen: nur geänderte Bänder zum Display
        uint32_t t0 = micros();
        lcdComposeCentre(lcdNxt[i], card, F, &lcdHits);
        lcdGlass(lcdNxt[i]);
        lcdDragBytes = lcdPushDiff(i, lcdNxt[i], uiF[i].p, false);
        uint16_t* t = uiF[i].p; uiF[i].p = lcdNxt[i]; lcdNxt[i] = t;      // das gesendete Bild ist jetzt das, was dasteht
        lcdUpg &= ~(1u << i);
        lcdDragUs = micros() - t0;
        lcdSig[i] = sig;
        continue;
      }
      if (i == LCD_CENTER) lcdComposeCentre(uiF[i].p, card, F, &lcdHits);
      else uiRowScale(uiF[i].p, card, UI_W * UI_H, lcdRestA32(off));
      if (F.kind != 0) lcdGlass(uiF[i].p);                 // leere Randplätze zeigen das Zifferblatt, das das Glas schon trägt
    }
    lcdPushFb(i);
    if (i == LCD_CENTER) lcdDiffOk = tpDrag;            // erstes Bild eines Zuges ist voll gesendet: ab jetzt Teilsendung
    lcdSig[i] = sig;
  }
}

// Karten im Leerlauf vorbereiten (eine pro Aufruf), damit der Wisch ohne Wartezeit beginnt
static bool lcdPrefetch() {
  if (!lcdUiOk || nHome.empty() || nS.confirm || (nS.mode != 1 && nS.mode != 2)) return false;
  LcdScene& S = lcdScA;
  lcdSceneSet(S, nS.mode, nS.fl, nS.room, nS.opt);
  static const int8_t order[LCD_NSLOT] = { 0, -1, 1, -2, 2, -3, 3 };
  for (int k = 0; k < LCD_NSLOT; k++) {
    int s = order[k];
    LcdFace F; lcdFaceOf(F, S.mode, S.fl, S.room, S.opt, s);
    if (F.kind && S.c[s + 3].sig != F.sig) { lcdCardGet(S, s, F); return true; }
  }
  return false;
}

// ---------------- Bedienung ----------------
static void lcdPollHa() {                               // Zustände holen; bei Fehlern seltener versuchen
  if (WiFi.status() != WL_CONNECTED) { lcdNextPoll = millis() + 5000; return; }
  nPoll();
  lcdNextPoll = millis() + (nError.length() ? 15000 : 4000);
}

// ---- Anfasser auf dem Ring: Lampe (Helligkeit) und Heizung (Soll) lassen sich durch Ziehen einstellen ----
static uint32_t slotPollAt = 0;                        // nächste Abfrage der Entitäten auf den Plätzen
static bool     lcdDragDirty = false;                  // Wert geändert, noch nicht an Home Assistant gesendet
static uint32_t lcdDragSentAt = 0;

static bool lcdDragCapable() {
  if (!nCtl() || nS.confirm || nHome.empty()) return false;
  const NOpt& o = nOpt();
  return !o.unav && !nColMode(o) && (o.t == NT_LIGHT || o.t == NT_CLIMATE);
}
static float lcdFracOf(const NOpt& o) {
  float f = o.t == NT_LIGHT ? (nCtMode(o) ? (o.ct - o.ctmin) / (float)(o.ctmax - o.ctmin) : (o.on ? o.bri / 100.0f : 0.0f)) : (o.set - 5) / 25.0f;
  return f < 0 ? 0 : f > 1 ? 1 : f;
}
static bool lcdKnobHit(int x, int y) {                 // Berührung nahe am Anfasser (großzügig, Finger sind dicker als der Knopf)
  if (!lcdDragCapable()) return false;
  float th = (135 + 270 * lcdFracOf(nOpt())) * 0.01745329f, R = 44 * UI_CQ;
  float dx = x - (120 + R * cosf(th)), dy = y - (120 + R * sinf(th));
  return dx * dx + dy * dy <= 34.0f * 34.0f;
}
static void lcdDragTo(int x, int y) {                  // Winkel der Fingerposition -> Wert auf dem Ring (270° ab 135°)
  float th = atan2f((float)(y - 120), (float)(x - 120)) * 57.29578f;
  if (th < 0) th += 360;
  float rel = th - 135; if (rel < 0) rel += 360;
  float fr = rel <= 270 ? rel / 270 : (rel > 315 ? 0.0f : 1.0f);   // Lücke unten: zum nächsten Ende
  NOpt& o = nOpt();
  if (nCtMode(o)) {                                    // Farbtemperatur in 50-K-Schritten
    int k = (int)(roundf((o.ctmin + fr * (o.ctmax - o.ctmin)) / 50.0f) * 50);
    if (k < o.ctmin) k = o.ctmin; if (k > o.ctmax) k = o.ctmax;
    if (k != o.ct || !o.on) { o.ct = k; o.on = true; lcdDragDirty = true; }
  } else if (o.t == NT_LIGHT) {
    int b = (int)(fr * 100 + 0.5f); if (b < 1) b = 1; if (b > 100) b = 100;
    if (b != o.bri || !o.on) { o.bri = b; o.on = true; lcdDragDirty = true; }
  } else {
    float v = roundf((5 + fr * 25) * 2) / 2; if (v < 5) v = 5; if (v > 30) v = 30;
    if (v != o.set) { o.set = v; lcdDragDirty = true; }
  }
  nTouch();                                            // Rückkehr zur Uhr nach 30 s zählt ab der letzten Bewegung
}
static void lcdDragSend() {
  if (!lcdDragCapable()) { lcdDragDirty = false; return; }
  NOpt& o = nOpt();
  if (nCtMode(o))      nCall("light", "turn_on", o.e, ",\"color_temp_kelvin\":" + String(o.ct));
  else if (o.t == NT_LIGHT) nCall("light", "turn_on", o.e, ",\"brightness_pct\":" + String(o.bri));
  else                 nCall("climate", "set_temperature", o.e, ",\"temperature\":" + String(o.set, 1));
  lcdDragDirty = false; lcdDragSentAt = millis();
}

static void lcdWheelPick(int x, int y) {               // Tippen auf den Farbkreis: Winkel = Farbton (0 oben, im Uhrzeigersinn), Abstand = Sättigung
  float dx = x + 0.5f - 120, dy = y + 0.5f - 120, d = sqrtf(dx * dx + dy * dy) / 120;
  if (d > 1.05f) return;
  float h = atan2f(dx, -dy) * 57.29578f; if (h < 0) h += 360;
  nSetHs(h, (d > 1 ? 1 : d) * 100);
  lcdNextPoll = millis() + 2000;                        // gleich danach nicht abfragen, sonst springt die Markierung
}

static void lcdDsCancel();                             // setzt das Mitziehen zurück (unten definiert)
static bool lcdFlickH(int dir);                        // Chip-Geste (schneller Wisch): gleiche Schiebe-Animation wie beim Mitziehen
static bool lcdFlickV(int sem, int vdir);
static void lcdHandleTouch(const TouchEv& e) {
  Serial.printf("Touch: Geste 0x%02X (%s) x=%d y=%d\n", e.gesture, gestureName(e.gesture), e.x, e.y);
  if (nS.mode == 0 && nPin && lcdUiOk) {                // Uhr mit bedienbarer Entität in der Mitte: Berührung gehört der Entität, nur „Menü“ öffnet die Räume
    nTouch();
    if (e.gesture >= 0x01 && e.gesture <= 0x04) { if (nColMode(nOpt())) { nLeaveCol(); lcdSig[LCD_CENTER] = 0; } return; }
    if (e.gesture != 0x05) return;
    const char* act = lcdHits.find(e.x, e.y);
    if (!act) return;
    String a(act);
    if (a == "menu") { nS.mode = 1; nS.confirm = false; nLeaveCol(); lcdPollHa(); return; }
    if (a == "wheel") lcdWheelPick(e.x, e.y); else nAct(a);
    lcdSig[LCD_CENTER] = 0; slotPollAt = millis() + 4000;
    return;
  }
  if (nS.mode == 0) {                                   // Uhr: Tippen öffnet die Räume
    if (e.gesture != 0x05) return;
    if (nHome.empty()) { lcdNote(LT("Keine Räume","No rooms"), LT("Home Assistant einrichten","Set up Home Assistant")); return; }
    nTapCenter();
    lcdPollHa();                                        // erst Zustände holen, dann zeichnen
    return;
  }
  if (e.gesture >= 0x01 && e.gesture <= 0x04) lcdDsCancel();   // Chip-Geste hat gewischt: das Mitziehen darf dieselbe Bewegung nicht noch einmal auswerten (sonst fehlt eine Etage/ein Raum)
  switch (e.gesture) {
    case 0x03: if (!lcdFlickH(+1)) nSwipeH(+1); break;  // schneller Wisch: Animation wie beim Mitziehen, sonst sofort umschalten
    case 0x04: if (!lcdFlickH(-1)) nSwipeH(-1); break;
    case 0x01: { int f0 = nS.fl, sem = lcdVInv ? +1 : -1; if (!lcdFlickV(sem, +1)) nSwipeV(sem); tpLogAdd(1, 0, 0, f0, nS.fl, 'C'); } break;
    case 0x02: { int f0 = nS.fl, sem = lcdVInv ? -1 : +1; if (!lcdFlickV(sem, -1)) nSwipeV(sem); tpLogAdd(2, 0, 0, f0, nS.fl, 'C'); } break;
    case 0x05: {
      const char* act = lcdHits.find(e.x, e.y);
      if (act) { String a(act); if (a == "wheel") lcdWheelPick(e.x, e.y); else nAct(a); }
      else if (nS.mode == 1) { nTapCenter(); }          // Raum öffnen
      break; }
    default: break;
  }
}

// ---------------- Wischen: Ansicht greifen und mit dem Finger verschieben ----------------
enum { DS_IDLE = 0, DS_PEND, DS_H, DS_V };
static uint8_t  dsState = DS_IDLE;
static int      dsX0 = 0, dsY0 = 0;                    // Aufsetzpunkt
static int      dsBX = 0, dsBY = 0;                    // Bezugspunkt nach der Totzone
static int      dsX = 0, dsY = 0;                      // letzte Fingerposition
static bool     dsDown = false, dsRel = false;
static void lcdDsCancel() { dsState = DS_IDLE; dsDown = false; dsRel = false; }
static uint8_t  dsUp = 0;                              // aufeinanderfolgende Ablesungen ohne Finger
static uint32_t dsTs[6]; static int dsXs[6], dsYs[6]; static uint32_t dsHi = 0;
static float    dsShownH = 0;                          // gezeigte Verschiebung (px; + = Band wandert nach links = nächstes)
static bool     dsAnyFrame = false;
static uint8_t  dsChipG = 0;                           // Wischgeste, die der Chip während des Mitziehens gemeldet hat (3 links, 4 rechts)
static float    dsTot = 0;                             // Gesamtweg seit dem Aufsetzen (px; + = Band nach links), für die Entscheidung beim Loslassen
static bool     dsHasN = false, dsHasP = false;       // gibt es nach links/rechts noch eine Karte
static int      dsVk = 0, dsVdir = 0, dsVsem = 0;      // senkrecht: gezeigte Zeilen, Richtung des Inhalts (-1 hoch / +1 runter), Etagenrichtung
static const uint16_t* dsVCard[LCD_COUNT];             // Karten der Zielansicht je Display
static UiHits   dsSavedHits, dsNextHits;
static int      dsTMode, dsTFl, dsTRoom, dsTOpt;       // Ziel der senkrechten Bewegung

static void dsPush(uint32_t ms, int x, int y) { uint32_t k = dsHi % 6; dsTs[k] = ms; dsXs[k] = x; dsYs[k] = y; dsHi++; }
static float dsVel(bool horiz) {                       // Fingergeschwindigkeit der letzten ~120 ms in px/ms (positiv = Koordinate wächst)
  if (dsHi < 2) return 0;
  uint32_t n = dsHi < 6 ? dsHi : 6;
  uint32_t last = (dsHi - 1) % 6, ref = last, tl = dsTs[last];
  for (uint32_t q = 1; q < n; q++) {
    uint32_t idx = (dsHi - 1 - q) % 6;
    if (tl - dsTs[idx] > 120) break;
    ref = idx;
  }
  if (ref == last) return 0;
  float dt = (float)(tl - dsTs[ref]);
  if (dt < 15) return 0;
  return (float)((horiz ? dsXs[last] - dsXs[ref] : dsYs[last] - dsYs[ref])) / dt;
}

// ---------------- Alarm-Popup ----------------
// Ein Ereignis aus widgets.h (alActive >= 0) übernimmt alle fünf Displays: außen pulsiert die Glocke, in der Mitte stehen
// Titel, Restzeit, der Halte-Knopf (löst die Aktion der Regel aus) und „Schließen“. Danach wird alles neu gezeichnet.
#define LCD_AL_HOLD_MS 900                             // so lange den Knopf halten, bis die Aktion ausgelöst wird
static bool     lcdAlOn = false;
static unsigned long lcdAlId = 0, lcdAlSkip = ~0UL;    // Ereignis-Nummer, die gerade gezeigt wird / die sich nicht zeichnen ließ
static uint32_t lcdAlT0 = 0, lcdAlSig = 0, lcdAlHold = 0, lcdAlDoneAt = 0, lcdAlIgnore = 0;
static uint8_t  lcdAlDone = 0, lcdAlUp = 0;            // Ergebnis der Aktion: 0 offen, 1 ausgeführt, 2 fehlgeschlagen; Ablesungen ohne Finger
static bool     lcdAlFull = true, lcdAlDown = false;   // erstes Bild der Mitte voll senden; Finger liegt auf
static uint32_t lcdAlQSig = 0;                          // Zustand der Warteschlangen-Karte auf dem Seitendisplay (0 = keine)
static int      lcdAlLvl = -1;                         // Pulsstufe 0..8, die auf den Außendisplays steht
static uint16_t* lcdAlBell = nullptr;                  // Glocke in aktueller Helligkeit

static int lcdAlLevel(uint32_t ms) {                   // Puls wie in der virtuellen Uhr: Deckkraft .65 bis 1, Periode 2 s
  float ph = (float)((ms - lcdAlT0) % 2000) / 2000.0f;
  return (int)((0.5f - 0.5f * cosf(6.2831853f * ph)) * 8 + 0.5f);
}
static inline uint32_t lcdAlA256(int lvl) { return 166 + 90 * lvl / 8; }

// ---- Kamerabild im Popup: die Mitte (Display 3) zeigt das Bild der Kamera aus der Regel ----
// Bild per HA-Kamera-Proxy holen (alle LCD_AL_CAM_MS), entpacken und als 240×240-Ausschnitt zeigen. Zoom per Knöpfe in der Mitte.
// Das Holen blockiert kurz (ca. 0,3 bis 1 s); während Halten, Antippen und nach der Aktion wird nicht geholt.
#define LCD_AL_CAM_MS 4000
#define LCD_AL_IMG_W 800
#define LCD_AL_IMG_H 600
static JPEGDEC   lcdAlJpg;
static uint16_t* lcdAlImg = nullptr;                   // entpacktes Kamerabild, RGB565
static uint16_t* lcdAlView = nullptr;                  // Ausschnitt 240×240
static int       lcdAlImgW = 0, lcdAlImgH = 0, lcdAlZoomK = 0;   // Maße des Bildes; Zoomstufe -2..5 (Faktor 1,3 hoch k), Start 1,0
static bool      lcdAlCamOn = false, lcdAlCamHave = false;
static uint32_t  lcdAlCamAt = 0, lcdAlFrame = 0;       // Zeitpunkt des letzten Holens; zählt neue Bilder
static float     lcdAlPanX = 0, lcdAlPanY = 0;         // Verschiebung des Ausschnitts gegen die Bildmitte, in Bildpunkten
static bool      lcdAlDrag = false;                    // Finger zieht das Bild
static int       lcdAlLX = 0, lcdAlLY = 0;

static uint8_t* lcdGetBin(const String& path, size_t* outLen, size_t cap = 400000) {   // Aufrufer gibt mit free() frei
  *outLen = 0;
  HaConfig c = haLoad();
  if (c.url.isEmpty() || c.token.isEmpty() || WiFi.status() != WL_CONNECTED) return nullptr;
  String url = haResolveHost(haNormalizeUrl(c.url));
  if (url.isEmpty()) return nullptr;
  WiFiClient plain; WiFiClientSecure tls; HTTPClient http;
  http.setConnectTimeout(3000); http.setTimeout(5000); http.useHTTP10(true);
  bool began;
  if (url.startsWith("https://")) { tls.setInsecure(); began = http.begin(tls, url + path); }
  else                            { began = http.begin(plain, url + path); }
  if (!began) return nullptr;
  http.addHeader("Authorization", "Bearer " + c.token);
  if (http.GET() != 200) { http.end(); return nullptr; }
  int len = http.getSize();
  size_t want = len > 0 ? (size_t)len : cap;
  if (want > cap) { http.end(); return nullptr; }
  uint8_t* buf = (uint8_t*)lcdAlloc(want);
  if (!buf) { http.end(); return nullptr; }
  WiFiClient* st = http.getStreamPtr();
  size_t got = 0; uint32_t t0 = millis();
  while ((http.connected() || st->available()) && got < want && millis() - t0 < 5000) {
    int av = st->available();
    if (av > 0) { size_t n = st->readBytes(buf + got, min((size_t)av, want - got)); got += n; t0 = millis(); }
    else delay(1);
  }
  http.end();
  if (got < 100 || (len > 0 && got != (size_t)len)) { free(buf); return nullptr; }
  *outLen = got;
  return buf;
}

static int lcdAlJpgDraw(JPEGDRAW* d) {
  if (!lcdAlImg) return 0;
  for (int y = 0; y < d->iHeight; y++) {
    int yy = d->y + y; if (yy >= lcdAlImgH) break;
    int w = d->iWidth; if (d->x + w > lcdAlImgW) w = lcdAlImgW - d->x;
    if (w > 0) memcpy(lcdAlImg + yy * lcdAlImgW + d->x, d->pPixels + y * d->iWidth, w * 2);
  }
  return 1;
}

static bool lcdAlCamFetch() {
  if (!lcdAlImg) return false;
  size_t n = 0;
  uint8_t* jpg = lcdGetBin("/api/camera_proxy/" + alRules[alActive].cam, &n);
  if (!jpg) return false;
  bool ok = false;
  if (lcdAlJpg.openRAM(jpg, (int)n, lcdAlJpgDraw)) {
    int w = lcdAlJpg.getWidth(), h = lcdAlJpg.getHeight(), div = 1;
    while ((w / div > LCD_AL_IMG_W || h / div > LCD_AL_IMG_H) && div < 8) div *= 2;
    if (w / div <= LCD_AL_IMG_W && h / div <= LCD_AL_IMG_H) {
      lcdAlImgW = w / div; lcdAlImgH = h / div;
      lcdAlJpg.setPixelType(RGB565_LITTLE_ENDIAN);
      ok = lcdAlJpg.decode(0, 0, div == 1 ? 0 : div == 2 ? JPEG_SCALE_HALF : div == 4 ? JPEG_SCALE_QUARTER : JPEG_SCALE_EIGHTH) == 1;
    }
    lcdAlJpg.close();
  }
  free(jpg);
  return ok;
}

static inline uint16_t lcdMix565(uint16_t a, uint16_t b, int f) {      // f 0..256
  int r = ((a >> 11) * (256 - f) + (b >> 11) * f) >> 8;
  int g = (((a >> 5) & 63) * (256 - f) + ((b >> 5) & 63) * f) >> 8;
  int bl = ((a & 31) * (256 - f) + (b & 31) * f) >> 8;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

// Quadratischen Ausschnitt (Kante = kürzere Bildseite / Zoom, um lcdAlPanX/Y verschoben) auf 240×240 skalieren; außerhalb schwarz
static float lcdAlSide() { return (float)(lcdAlImgW < lcdAlImgH ? lcdAlImgW : lcdAlImgH) / powf(1.3f, (float)lcdAlZoomK); }
static void lcdAlCamRender(uint16_t* dst) {
  if (!lcdAlImg || lcdAlImgW < 2 || lcdAlImgH < 2) { memset(dst, 0, (size_t)UI_W * UI_H * 2); return; }
  const int W = lcdAlImgW, H = lcdAlImgH;
  float side = lcdAlSide(), step = side / UI_W;
  float mx = (W - side) * 0.5f, my = (H - side) * 0.5f;                  // so weit darf die Mitte wandern (negativ: Bild kleiner als Ausschnitt)
  if (mx < 0) mx = 0; if (my < 0) my = 0;
  if (lcdAlPanX < -mx) lcdAlPanX = -mx; if (lcdAlPanX > mx) lcdAlPanX = mx;
  if (lcdAlPanY < -my) lcdAlPanY = -my; if (lcdAlPanY > my) lcdAlPanY = my;
  float x0 = W * 0.5f + lcdAlPanX - side * 0.5f, y0 = H * 0.5f + lcdAlPanY - side * 0.5f;
  for (int y = 0; y < UI_H; y++) {
    float sy = y0 + (y + 0.5f) * step - 0.5f;
    uint16_t* row = dst + y * UI_W;
    if (sy < 0 || sy > H - 1) { memset(row, 0, UI_W * 2); continue; }
    int iy = (int)sy, iy1 = iy + 1 < H ? iy + 1 : iy, fy = (int)((sy - iy) * 256);
    const uint16_t* r0 = lcdAlImg + iy * W; const uint16_t* r1 = lcdAlImg + iy1 * W;
    for (int x = 0; x < UI_W; x++) {
      float sx = x0 + (x + 0.5f) * step - 0.5f;
      if (sx < 0 || sx > W - 1) { row[x] = 0; continue; }
      int ix = (int)sx, ix1 = ix + 1 < W ? ix + 1 : ix, fx = (int)((sx - ix) * 256);
      row[x] = lcdMix565(lcdMix565(r0[ix], r0[ix1], fx), lcdMix565(r1[ix], r1[ix1], fx), fy);
    }
  }
}

static bool lcdAlertBegin() {
  if (!uiBellBuild()) return false;
  if (!lcdAlBell) lcdAlBell = (uint16_t*)lcdAlloc(UI_BELL * UI_BELL * 2);
  if (!lcdAlBell) return false;
  lcdSetFmt(false);
  tpDrag = false; tpArmed = false; dsState = DS_IDLE; dsRel = false; dsDown = false; lcdDiffOk = false;
  lcdAlId = alId; lcdAlT0 = millis(); lcdAlSig = 0; lcdAlHold = 0; lcdAlDone = 0; lcdAlDoneAt = 0; lcdAlLvl = -1; lcdAlUp = 0; lcdAlQSig = 0;
  lcdAlFull = true; lcdAlDown = tpPrevF != 0; lcdAlIgnore = millis() + 400;   // ein Finger, der schon aufliegt, löst nichts aus
  for (int i = 0; i < LCD_COUNT; i++) { lcdSig[i] = 0; if (i != LCD_CENTER) lcd[i]->fillScreen(LCD_BLACK); }
  lcdAlCamOn = alRules[alActive].cam.length() > 0 && wgEntityOk(alRules[alActive].cam);
  lcdAlCamHave = false; lcdAlCamAt = 0; lcdAlZoomK = 0; lcdAlFrame = 0; lcdAlPanX = lcdAlPanY = 0; lcdAlDrag = false;
  if (lcdAlCamOn) {
    lcdAlImg = (uint16_t*)lcdAlloc((size_t)LCD_AL_IMG_W * LCD_AL_IMG_H * 2);
    lcdAlView = (uint16_t*)lcdAlloc((size_t)UI_W * UI_H * 2);
    if (!lcdAlImg || !lcdAlView) {                    // zu wenig Speicher: ohne Kamerabild weiter
      if (lcdAlImg) free(lcdAlImg);
      if (lcdAlView) free(lcdAlView);
      lcdAlImg = lcdAlView = nullptr; lcdAlCamOn = false;
    }
  }
  lcdAlOn = true;
  return true;
}

static void lcdAlertEnd() {
  if (lcdAlImg) { free(lcdAlImg); lcdAlImg = nullptr; }
  if (lcdAlView) { free(lcdAlView); lcdAlView = nullptr; }
  lcdAlCamOn = false; lcdAlCamHave = false;
  lcdAlOn = false; lcdAlHold = 0;
  tpArmed = false; tpDrag = false; dsState = DS_IDLE; dsRel = false; dsDown = false;
  tpGuardUntil = millis() + 500;                        // der Finger vom Schließen darf nichts im Menü auslösen
  for (int i = 0; i < LCD_COUNT; i++) lcdSig[i] = 0;
  lcdUpg = 0; lcdDiffOk = false; lcdHits.n = 0;
  nTouch();
}

static void lcdAlertCentre(int lvl, int left, float prog) {
  AlRule& r = alRules[alActive];
  UiAlert a; memset(&a, 0, sizeof a);
  String nm = r.actName.length() ? r.actName : String(LT("Öffnen","Open"));
  lcdCopy(a.title, sizeof a.title, alTitle(alActive));
  lcdCopy(a.btnS, sizeof a.btnS, nm);
  lcdCopy(a.btn, sizeof a.btn, r.hold ? nm + LT(" (halten)"," (hold)") : nm);
  a.left = left; a.hasAct = r.act.length() > 0; a.hold = prog; a.done = lcdAlDone;
  uint32_t pa = lcdAlA256(lvl); a.pulse = pa > 255 ? 255 : pa;
  a.cam = lcdAlCamOn; a.img = lcdAlCamHave; a.zoomK = lcdAlZoomK;
  const int c = LCD_CENTER;
  UiFb fb; fb.p = lcdNxt[c]; fb.amul = 255;
  if (a.cam) lcdAlCamRender(lcdNxt[c]);               // Kamera-Alarm: Bild (oder Schwarz) zuerst, die Bedienung kommt darüber
  uiDrawAlert(fb, a, &lcdHits);
  lcdGlass(lcdNxt[c]);
  if (lcdQ12On) lcdSetFmt(false);   // volle Bilder nie im 12-Bit-Modus senden (sonst falsche Farben)
  lcdFmt16One(c);
  if (lcdAlFull) { lcd[c]->draw16bitRGBBitmap(0, 0, lcdNxt[c], UI_W, UI_H); lcdAlFull = false; }
  else lcdPushDiff(c, lcdNxt[c], uiF[c].p, false);      // nur Titel, Zähler oder Knopf haben sich geändert
  uint16_t* t = uiF[c].p; uiF[c].p = lcdNxt[c]; lcdNxt[c] = t;
  lcdUpg &= ~(1u << c);
}

static void lcdAlertStep() {
  uint32_t ms = millis();
  if (lcdAlDone == 1 && ms - lcdAlDoneAt > 2200) { alEnd(); return; }
  float prog = 0;
  if (lcdAlHold && lcdAlDone == 0) {
    prog = (float)(ms - lcdAlHold) / (float)LCD_AL_HOLD_MS;
    if (prog >= 1) {                                    // lange genug gehalten: Aktion der Regel auslösen
      lcdAlHold = 0; prog = 0;
      lcdAlDone = alRunAction() ? 1 : 2; lcdAlDoneAt = millis();
    }
  }
  if (lcdAlCamOn) alUntil = ms + 60000;                 // Kamera-Alarm läuft nicht ab, er bleibt bis zum X
  int left = lcdAlCamOn ? 0 : (alUntil > ms ? (int)((alUntil - ms + 999) / 1000) : 0);
  int lvl = lcdAlLevel(ms);
  uint32_t sig = lcdHi(lcdHi(lcdHi(lcdHi(lcdHi(lcdHi(lcdHi(lcdHi(0x41, lvl), left), (int)(prog * 20)), lcdAlDone), lcdAlZoomK), (int)lcdAlFrame), (int)lcdAlPanX), (int)lcdAlPanY) | 1;
  if (sig != lcdAlSig) { lcdAlSig = sig; lcdAlertCentre(lvl, left, prog); }
  if (lvl != lcdAlLvl) {
    lcdAlLvl = lvl;
    uiBellFrame(lcdAlBell, lcdAlA256(lvl));
    if (lcdQ12On) lcdSetFmt(false);   // volle Bilder nie im 12-Bit-Modus senden (sonst falsche Farben)
    lcdFmt16All();
    for (int i = 0; i < LCD_COUNT; i++) if (i != LCD_CENTER && !(alQN > 0 && i == LCD_COUNT - 1)) lcd[i]->draw16bitRGBBitmap(UI_BELL_X, UI_BELL_X, lcdAlBell, UI_BELL, UI_BELL);
  }
  {                                                      // Folge-Alarme: Karte auf dem rechten Seitendisplay statt der Glocke
    uint32_t qs = 0;
    if (alQN > 0) { String t = alQTitle(0); qs = (uint32_t)alQN * 2654435761u; for (size_t k = 0; k < t.length(); k++) qs = qs * 31 + (uint8_t)t[k]; qs |= 1; }
    if (qs != lcdAlQSig) {
      lcdAlQSig = qs;
      const int side = LCD_COUNT - 1;
      if (qs) {
        UiFb fb; fb.p = lcdTmp; fb.amul = 255;
        uiDrawAlertSide(fb, alQTitle(0).c_str(), alQN - 1);
        lcdGlass(lcdTmp);
        if (lcdQ12On) lcdSetFmt(false);   // volle Bilder nie im 12-Bit-Modus senden (sonst falsche Farben)
        lcdFmt16One(side);
        lcd[side]->draw16bitRGBBitmap(0, 0, lcdTmp, UI_W, UI_H);
      } else {                                           // Schlange leer: Glocke wieder zeigen
        lcd[side]->fillScreen(LCD_BLACK);
        lcdAlLvl = -1;
      }
    }
  }
  if (lcdAlCamOn) {
    if (!lcdAlHold && !lcdAlDown && lcdAlDone != 1 && (lcdAlCamAt == 0 || ms - lcdAlCamAt > LCD_AL_CAM_MS)) {
      lcdAlCamAt = ms;                                  // auch bei Fehlschlag erst nach dem Takt wieder versuchen
      if (lcdAlCamFetch()) { lcdAlCamHave = true; lcdAlFrame++; }
    }
  }
}

// Berührung im Popup: „Schließen“ wirkt sofort, der Aktionsknopf erst nach 0,9 s Halten
static void lcdAlertTouch(const TouchEv& e, bool down, uint32_t ms) {
  bool fresh = down && !lcdAlDown;
  lcdAlDown = down;
  lcdAlUp = down ? 0 : (lcdAlUp < 250 ? lcdAlUp + 1 : lcdAlUp);
  const char* act = down ? lcdHits.find(e.x, e.y) : nullptr;
  if (fresh && ms >= lcdAlIgnore && act) {
    if (!strcmp(act, "aclose")) { alEnd(); return; }
    if (!strcmp(act, "zin"))  { if (lcdAlZoomK < 5)  lcdAlZoomK++; return; }       // Zoom: Aussehen ändert sich über die Prüfsumme in lcdAlertStep
    if (!strcmp(act, "zout")) { if (lcdAlZoomK > -2) lcdAlZoomK--; return; }
    if (!strcmp(act, "aopen") && lcdAlDone != 1) {
      lcdAlDone = 0;                                    // nach „Fehlgeschlagen“ ist ein neuer Versuch möglich
      if (alRules[alActive].hold) lcdAlHold = ms;
      else { lcdAlDone = alRunAction() ? 1 : 2; lcdAlDoneAt = millis(); }       // ohne Halten: ein Tippen genügt
      return;
    }
  }
  if (lcdAlHold && ((down && (!act || strcmp(act, "aopen"))) || lcdAlUp >= 2)) lcdAlHold = 0;   // abgerutscht oder losgelassen
  if (lcdAlCamOn && lcdAlCamHave) {                     // mit dem Finger über das Bild fahren: der Ausschnitt wandert mit
    if (!down) lcdAlDrag = false;
    else if (fresh && ms >= lcdAlIgnore && !act) { lcdAlDrag = true; lcdAlLX = e.x; lcdAlLY = e.y; }
    else if (lcdAlDrag) {
      float step = lcdAlSide() / UI_W;
      lcdAlPanX -= (e.x - lcdAlLX) * step; lcdAlPanY -= (e.y - lcdAlLY) * step;
      lcdAlLX = e.x; lcdAlLY = e.y;
    }
  }
}

// Berührung abfragen (höchstens alle 10 ms). Mit inFrame = true aus der Bildausgabe heraus: nur Fingerlage und Loslassen
// verfolgen, nichts auslösen. Der Chip hält die letzte Geste samt Koordinaten fest und liefert zwischendurch Fehlablesungen
// (alles 0 oder Fantasiewerte, z. B. 5 Finger bei y=512). Eine Geste zählt deshalb nur nach einem frischen Fingerkontakt.
static void lcdTouchStep(bool inFrame) {
  uint32_t ms = millis();
  if (!tpFound || ms - lcdLastPoll < 10) return;
  lcdLastPoll = ms;
  uint8_t b[6];
  if (!tpReadRegs(0x01, b, 6)) return;
  TouchEv e;
  e.gesture = b[0]; e.fingers = b[1] & 0x0F;
  uint8_t ev = b[2] >> 6;
  e.x = ((b[2] & 0x0F) << 8) | b[3];
  e.y = ((b[4] & 0x0F) << 8) | b[5];
  bool zero = !(b[0] | b[1] | b[2] | b[3] | b[4] | b[5]);
  bool sane = e.fingers <= 2 && e.x < 260 && e.y < 260 && b[0] <= 0x0C;
  char note = 0;
  if (zero || !sane) { tpZCount++; return; }            // Fehlablesung, ganz ignorieren
  bool down = e.fingers > 0;
  if (down) lcdTouchAt = ms;
  if (lcdAlOn) {                                        // Alarm-Popup: eigene Auswertung, keine Wischgesten
    if (!inFrame) lcdAlertTouch(e, down, ms);
    tpLastG = e.gesture; tpPrevF = e.fingers; tpPrevEv = ev;
    return;
  }
  if (down && tpPrevF == 0 && e.gesture == 0) {         // neuer Fingerkontakt
    tpArmed = true; tpDrag = false; dsState = DS_IDLE; dsRel = false; dsDown = false; dsUp = 0; dsHi = 0; dsChipG = 0;
    if (!inFrame && ms >= tpGuardUntil) {
      if (lcdKnobHit(e.x, e.y)) { tpDrag = true; tpArmed = false; note = 'D'; }          // Anfasser gepackt
      else if (lcdUiOk && !nS.confirm && (nS.mode == 1 || nS.mode == 2)) {
        dsState = DS_PEND; dsX0 = dsX = e.x; dsY0 = dsY = e.y; dsDown = true; dsPush(ms, e.x, e.y);
      }
    }
  }
  if (tpDrag && !inFrame) {
    if (down) lcdDragTo(e.x, e.y);                      // beim Ziehen nur die Anzeige; Home Assistant bekommt den Wert erst beim Loslassen
    else {                                              // losgelassen: Wert endgültig senden, die Wischgeste danach verwerfen
      tpDrag = false; tpArmed = false;
      if (lcdDragDirty) lcdDragSend();
      lcdNextPoll = millis() + 2000;
    }
  }
  if (dsState != DS_IDLE) {
    if (e.gesture == 0x03 || e.gesture == 0x04) dsChipG = e.gesture;
    if (down) { dsX = e.x; dsY = e.y; dsDown = true; dsUp = 0; dsPush(ms, e.x, e.y); }
    else if (dsDown && (e.gesture != 0 || ++dsUp >= 2)) { dsDown = false; dsRel = true; }
  }
  if (e.gesture != 0 && tpArmed) {
    tpArmed = false;
    note = ms < tpGuardUntil ? 'i' : 'G';
  }
  if (note || e.gesture != tpLastG || e.fingers != tpPrevF || ev != tpPrevEv) tpLogAdd(e.gesture, e.fingers, ev, e.x, e.y, note);
  tpLastG = e.gesture; tpPrevF = e.fingers; tpPrevEv = ev;
  if (note == 'G' && !inFrame) lcdHandleTouch(e);
}

// Alle fünf Displays in der Reihenfolge Mitte, Nachbarn, Ränder
static const int8_t kLcdOrder[LCD_COUNT] = { 2, 1, 3, 0, 4 };

// --- waagerecht: Band aus Karten, d = Verschiebung in px (-240..240, + = Band nach links) ---
// Zwischenbilder gehen mit 12 Bit und nur als geänderte Bänder raus (schnell). Das letzte Bild steht danach wieder
// in voller Farbtiefe: die Displays werden im Leerlauf nachgeschickt (lcdUpg).
static void lcdFrameH(float d, bool last) {
  uint32_t t0 = millis();
  LcdScene& S = lcdScA;
  float p = d / 240.0f;
  int sh, sA, sB;
  if (d >= 0) { sh = (int)(d + 0.5f); sA = 0; sB = 1; } else { sh = (int)(240 + d + 0.5f); sA = -1; sB = 0; }
  if (sh > UI_W) sh = UI_W;
  if (sh < 0) sh = 0;
  if (!last && lcdQ12) lcdSetFmt(true);
  uint32_t bytes = 0;
  for (int k = 0; k < LCD_COUNT; k++) {
    int i = kLcdOrder[k], s = i - LCD_CENTER;
    const uint16_t* A = lcdSlot(S, s + sA);
    const uint16_t* B = lcdSlot(S, s + sB);
    uiCompStrip(lcdNxt[i], A, uiDimA32((float)(s + sA) - p), B, uiDimA32((float)(s + sB) - p), sh);
    lcdGlass(lcdNxt[i]);
    uint32_t t1 = micros();
    bytes += lcdPushDiff(i, lcdNxt[i], uiF[i].p, lcdQ12On);
    lcdDiffUs = micros() - t1;
    uint16_t* t = uiF[i].p; uiF[i].p = lcdNxt[i]; lcdNxt[i] = t;          // das gesendete Bild ist jetzt das, was dasteht
    lcdSig[i] = 0;                                      // zeigt jetzt ein Zwischenbild
    if (lcdQ12On) lcdUpg |= (uint8_t)(1u << i);         // steht nur in 12 Bit da
    lcdTouchStep(true);
  }
  dsAnyFrame = true;
  lcdFrameBytes = bytes;
  lcdFrameMs = millis() - t0;
}

// Ruhezustand nach der Bewegung eintragen (alle außer der Mitte zeigen schon das Endbild)
static void lcdMarkRest() {
  for (int i = 0; i < LCD_COUNT; i++) {
    if (i == LCD_CENTER) { lcdSig[i] = 0; continue; }
    LcdFace F; lcdFaceOf(F, nS.mode, nS.fl, nS.room, nS.opt, i - LCD_CENTER);
    lcdSig[i] = lcdDispSig(F.sig, i, false);
  }
}

static float lcdRubber(float d, bool hasNext, bool hasPrev) {      // am Ende der Liste gibt das Band nur ein Stück nach
  if (d > 0 && !hasNext) { d *= 0.3f; return d > 45 ? 45 : d; }
  if (d < 0 && !hasPrev) { d *= 0.3f; return d < -45 ? -45 : d; }
  return d > 240 ? 240 : d < -240 ? -240 : d;
}

static void lcdFinishH(float want, float tot) {
  LcdScene& S = lcdScA;
  float d = dsShownH, v = -dsVel(true);                 // Band wandert gegen die Fingerrichtung der x-Achse
  bool hasNext = dsHasN, hasPrev = dsHasP;
  float at = fabsf(tot);                                // Gesamtweg vom Aufsetzen an (die Totzone zählt mit), nicht nur der Weg danach
  int dir = 0;
  if (tot > 0 && hasNext && (at > 45 || (v > 0.2f && at > 10))) dir = +1;
  else if (tot < 0 && hasPrev && (at > 45 || (v < -0.2f && at > 10))) dir = -1;
  if (dir == 0 && dsChipG == 0x03 && hasNext && at > 6) dir = +1;       // der Chip hat einen Wisch erkannt: gilt auch bei kurzem Weg
  else if (dir == 0 && dsChipG == 0x04 && hasPrev && at > 6) dir = -1;
  dsChipG = 0;
  float T = dir * 240.0f, rem = T - d;
  int steps = fabsf(rem) < 0.5f ? 0 : (fabsf(rem) > 140 ? 2 : 1);
  if (!dsAnyFrame && dir == 0) return;                  // es wurde nichts gezeigt, nichts zu tun
  if (steps == 0 && dsAnyFrame) steps = 1;
  for (int k = 1; k <= steps; k++) {
    float t = (float)k / steps, e = 1 - (1 - t) * (1 - t);
    lcdFrameH(k == steps ? T : d + rem * e, k == steps);
  }
  if (dir) {
    int before = nS.mode == 1 ? nS.room : nS.opt;
    nSwipeH(dir);
    int after = nS.mode == 1 ? nS.room : nS.opt;
    if (after != before) { lcdSceneRotate(S, dir); lcdMarkRest(); return; }
    for (int i = 0; i < LCD_COUNT; i++) lcdSig[i] = 0;
    return;
  }
  lcdMarkRest();
}

// --- senkrecht: neue Ansicht schiebt die alte aus dem Bild ---
static void lcdScrollSa(int i, int sa) {
  Arduino_DataBus* b = lcdBus[i];
  b->beginWrite(); b->writeCommand(0x37); b->write16((uint16_t)sa); b->endWrite();
}
static void lcdScrollDef(int i) {
  Arduino_DataBus* b = lcdBus[i];
  b->beginWrite(); b->writeCommand(0x33); b->write16(0); b->write16(UI_H); b->write16(lcdVsMode ? 80 : 0); b->endWrite();
}

// Zeilen [r0, r1) der Zielansicht von Display i (abgedunkelt) nach dst
static void lcdNewRows(int i, int r0, int r1, uint16_t* dst) {
  const uint16_t* src = (i == LCD_CENTER) ? lcdNew2 : dsVCard[i];
  uint32_t a = (i == LCD_CENTER) ? 32 : lcdRestA32(i - LCD_CENTER);
  for (int r = r0; r < r1; r++) uiRowScale(dst + (size_t)(r - r0) * UI_W, src ? src + (size_t)r * UI_W : nullptr, UI_W, a);
}

// Hardware-Bildlauf: Zeilen der Ziel- bzw. Ausgangsansicht nachschreiben und den Startpunkt des Bildlaufs setzen
static void lcdStepV(int k0, int k1) {
  if (k0 == k1) return;
  uint32_t t0 = millis();
  bool grow = k1 > k0;
  int lo = grow ? k0 : k1, hi = grow ? k1 : k0;
  int r0 = dsVdir < 0 ? lo : UI_H - hi, r1 = dsVdir < 0 ? hi : UI_H - lo;
  int sa = (dsVdir < 0 ? k1 : UI_H - k1) % UI_H;
  for (int k = 0; k < LCD_COUNT; k++) {
    int i = kLcdOrder[k];
    const uint16_t* src;
    if (grow) { lcdNewRows(i, r0, r1, lcdTmp); src = lcdTmp; }
    else src = uiF[i].p + (size_t)r0 * UI_W;                              // alte Ansicht liegt unverändert in uiF
    if (lcdQ12On) lcdSetFmt(false);   // volle Bilder nie im 12-Bit-Modus senden (sonst falsche Farben)
    lcdFmt16One(i);
    lcd[i]->draw16bitRGBBitmap(0, r0, (uint16_t*)src, UI_W, r1 - r0);
    lcdScrollSa(i, sa);
    lcdTouchStep(true);
  }
  lcdVStepMs = millis() - t0;
}

// Wie waagerecht: Bild im Speicher mischen, nur geänderte Bänder mit 12 Bit senden; danach holt der Leerlauf die volle Farbtiefe nach
static void lcdFrameV(int kk) {
  uint32_t t0 = millis();
  if (lcdQ12) lcdSetFmt(true);
  for (int k = 0; k < LCD_COUNT; k++) {
    int i = kLcdOrder[k];
    const uint16_t* T = (i == LCD_CENTER) ? lcdNew2 : dsVCard[i];
    uint32_t aT = (i == LCD_CENTER) ? 32 : lcdRestA32(i - LCD_CENTER);
    uiCompVert(lcdNxt[i], uiF[i].p, T, aT, kk, dsVdir);
    lcdPushDiff(i, lcdNxt[i], lcdShown[i], lcdQ12On);
    uint16_t* t = lcdShown[i]; lcdShown[i] = lcdNxt[i]; lcdNxt[i] = t;
    lcdSig[i] = 0;
    if (lcdQ12On) lcdUpg |= (uint8_t)(1u << i);
    lcdTouchStep(true);
  }
  lcdFrameMs = millis() - t0;
}

// Ziel der senkrechten Bewegung; false = es gibt keins (erste/letzte Etage)
static bool lcdVTarget(int sem) {
  if (nS.mode == 2) { dsTMode = 1; dsTFl = nS.fl; dsTRoom = nS.room; dsTOpt = nS.opt; return true; }
  int n = nS.fl + sem;
  if (n < 0 || n >= (int)nHome.size() || n >= (int)nS.lastRoom.size()) return false;
  dsTMode = 1; dsTFl = n; dsTRoom = nS.lastRoom[n]; dsTOpt = 0;
  return true;
}

static void lcdVBegin() {
  LcdScene& B = lcdScB;
  lcdSceneSet(B, dsTMode, dsTFl, dsTRoom, dsTOpt);
  static const int8_t ord[LCD_COUNT] = { 0, -1, 1, -2, 2 };
  for (int k = 0; k < LCD_COUNT; k++) { lcdSlot(B, ord[k]); lcdTouchStep(true); }      // Zielkarten zeichnen
  for (int i = 0; i < LCD_COUNT; i++) {
    LcdFace F; lcdFaceOf(F, B.mode, B.fl, B.room, B.opt, i - LCD_CENTER);
    dsVCard[i] = lcdCardGet(B, i - LCD_CENTER, F);            // freie Plätze zeigen den Zifferblatt-Hintergrund
    if (i == LCD_CENTER) lcdComposeCentre(lcdNew2, dsVCard[i], F, &dsNextHits);
  }
  dsSavedHits = lcdHits; lcdHits.n = 0;
  dsVk = 0;
  if (!lcdHwScroll) for (int i = 0; i < LCD_COUNT; i++) memcpy(lcdShown[i], uiF[i].p, (size_t)UI_W * UI_H * 2);
  if (lcdHwScroll) for (int i = 0; i < LCD_COUNT; i++) lcdScrollDef(i);
}

static void lcdVSetK(int k) {
  if (k < 0) k = 0;
  if (k > UI_H) k = UI_H;
  if (k == dsVk) return;
  if (lcdHwScroll) lcdStepV(dsVk, k); else lcdFrameV(k);
  dsVk = k;
}

static void lcdFinishV(int moved) {
  int k = dsVk;
  float vt = dsVdir * dsVel(false);                     // Fingergeschwindigkeit in Bewegungsrichtung
  bool commit = moved > 90 || (vt > 0.4f && moved > 15);
  int T = commit ? UI_H : 0;
  if (k != T) {
    {
      uint32_t t0 = millis(), dur = 90 + (uint32_t)(abs(T - k) * 0.7f);
      for (;;) {
        float t = (float)(millis() - t0) / dur;
        if (t >= 1) break;
        float e = 1 - (1 - t) * (1 - t);
        lcdVSetK(k + (int)((T - k) * e));
      }
      lcdVSetK(T);
    }
  }
  if (lcdHwScroll) for (int i = 0; i < LCD_COUNT; i++) lcdScrollSa(i, 0);
  if (!commit) { lcdHits = dsSavedHits; return; }
  // Ansicht übernehmen
  for (int i = 0; i < LCD_COUNT; i++) {                  // uiF spiegelt wieder, was auf dem Display steht
    if (i == LCD_CENTER) memcpy(uiF[i].p, lcdNew2, (size_t)UI_W * UI_H * 2);
    else uiRowScale(uiF[i].p, dsVCard[i], UI_W * UI_H, lcdRestA32(i - LCD_CENTER));
  }
  { int f0 = nS.fl; nSwipeV(dsVsem); tpLogAdd(dsVsem > 0 ? 1 : 2, (uint8_t)nHome.size(), 0, f0, nS.fl, 'V'); }   // Protokoll: Etage vorher/nachher
  bool same = nS.mode == dsTMode && nS.fl == dsTFl && nS.room == dsTRoom;
  if (same) {
    LcdScene t = lcdScA; lcdScA = lcdScB; lcdScB = t;    // Zielkarten werden zu den aktuellen
    lcdHits = dsNextHits;
    for (int i = 0; i < LCD_COUNT; i++) {
      LcdFace F; lcdFaceOf(F, nS.mode, nS.fl, nS.room, nS.opt, i - LCD_CENTER);
      lcdSig[i] = lcdDispSig(F.sig, i, false);
    }
    lcdUpg |= (1u << LCD_COUNT) - 1;                     // nach dem Bildlauf alle Displays im Leerlauf einmal komplett neu schicken
  } else {
    for (int i = 0; i < LCD_COUNT; i++) lcdSig[i] = 0;
  }
}

// Schneller Wisch, den der Chip meldet, bevor das Mitziehen begonnen hat: dieselbe Animation bis zum Ziel abspielen
static bool lcdFlickOk() { return lcdUiOk && !nHome.empty() && !nS.confirm && (nS.mode == 1 || (nS.mode == 2 && !nColMode(nOpt()))); }
static bool lcdFlickH(int dir) {
  if (!lcdFlickOk()) return false;
  lcdSceneSet(lcdScA, nS.mode, nS.fl, nS.room, nS.opt);
  dsHasN = lcdHasSlot(lcdScA, +1); dsHasP = lcdHasSlot(lcdScA, -1);
  if (dir > 0 ? !dsHasN : !dsHasP) return false;       // am Ende der Liste: nichts zu schieben
  dsState = DS_H; dsShownH = 0; dsAnyFrame = false;
  dsSavedHits = lcdHits; lcdHits.n = 0;
  lcdFinishH(dir * 100.0f, dir * 100.0f);              // weit genug, damit der Wisch sicher übernommen wird
  dsState = DS_IDLE; dsRel = false;
  return true;
}
static bool lcdFlickV(int sem, int vdir) {
  if (!lcdFlickOk()) return false;
  if (!lcdVTarget(sem)) return false;                  // erste/letzte Etage
  dsState = DS_V; dsBY = dsY; dsVdir = vdir; dsVsem = sem;
  lcdVBegin();
  lcdFinishV(UI_H);
  dsState = DS_IDLE; dsRel = false;
  return true;
}

// Wird in jedem Durchlauf nach der Berührungsabfrage aufgerufen und steuert das Mitziehen
static void lcdDragService() {
  if (dsState == DS_IDLE) return;
  if (nS.mode == 0 || !lcdUiOk) { dsState = DS_IDLE; return; }
  if (dsState == DS_PEND) {
    if (dsRel) { dsState = DS_IDLE; return; }                // war ein Tipp, den die Chip-Geste meldet
    int dx = dsX - dsX0, dy = dsY - dsY0;
    if (abs(dx) < 10 && abs(dy) < 10) return;
    nTouch();
    if (nS.mode == 2 && nColMode(nOpt())) {             // Farbkreis: Wischen verlässt ihn, es wird nicht weitergeblättert
      nLeaveCol(); tpArmed = false; dsState = DS_IDLE; lcdSig[LCD_CENTER] = 0;
      return;
    }
    if (abs(dy) * 2 <= abs(dx) * 3) {                    // waagerecht, auch bei schrägem Wisch (Arm beschreibt einen Bogen); senkrecht nur, wenn deutlich senkrecht
      dsState = DS_H; tpArmed = false; dsBX = dsX; dsShownH = 0; dsAnyFrame = false;
      lcdSceneSet(lcdScA, nS.mode, nS.fl, nS.room, nS.opt);
      dsHasN = lcdHasSlot(lcdScA, +1); dsHasP = lcdHasSlot(lcdScA, -1);
      dsSavedHits = lcdHits; lcdHits.n = 0;
    } else {
      int sem = ((dy < 0) ? +1 : -1) * (lcdVInv ? -1 : 1);   // Finger hoch = Liste läuft nach oben = tiefere Etage (wie Chip-Geste 0x02)
      if (!lcdVTarget(sem)) { dsState = DS_IDLE; return; }  // erste/letzte Etage: nichts zu tun
      dsState = DS_V; tpArmed = false; dsBY = dsY; dsVdir = dy < 0 ? -1 : +1; dsVsem = sem;
      lcdVBegin();
    }
    return;
  }
  nTouch();
  if (dsState == DS_H) {
    float want = lcdRubber(-(float)(dsX - dsBX), dsHasN, dsHasP);
    if (!dsRel && (fabsf(want - dsShownH) >= 3.0f || (!dsAnyFrame && fabsf(want) >= 1.0f))) { lcdFrameH(want, false); dsShownH = want; }
    if (dsRel) {
      if (!dsAnyFrame) lcdHits = dsSavedHits;
      lcdFinishH(want, -(float)(dsX - dsX0));
      dsState = DS_IDLE; dsRel = false;
    }
    return;
  }
  if (dsState == DS_V) {
    int moved = dsVdir < 0 ? dsBY - dsY : dsY - dsBY;
    if (!dsRel) lcdVSetK(moved);
    if (dsRel) {
      lcdFinishV(moved);
      dsState = DS_IDLE; dsRel = false;
    }
  }
}

// im Hauptloop aufrufen
// Zeigt die Uhr, wird alle paar Sekunden ein Display neu aufgebaut (Farbfehler o. ä. bleiben so nie lange stehen)
// ---- Entitäten und Kacheln auf den übrigen Plätzen ----
static String   slotJson[LCD_COUNT];
static uint32_t slotAt[LCD_COUNT];

static uint32_t lcdFnv(uint32_t h, const char* s) { while (s && *s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static String lcdUnq(const String& s, int& p) {            // JSON-Text ab dem nächsten Anführungszeichen ab p lesen
  int a = s.indexOf('"', p); if (a < 0) { p = -1; return ""; }
  int b = a + 1; while (b < (int)s.length() && s[b] != '"') { if (s[b] == '\\') b++; b++; }
  if (b >= (int)s.length()) { p = -1; return ""; }
  p = b + 1; return wgUnescape(s.substring(a + 1, b));
}
static void lcdFmtTemp(char* out, size_t n, const String& v) {
  if (!v.length()) { snprintf(out, n, "-"); return; }
  int r = (int)lroundf(v.toFloat());
  snprintf(out, n, "%s%d°", r < 0 ? "-" : "", abs(r));
}
static const char* lcdWxText(const char* c) {
  static const struct { const char* k; const char* de; const char* en; } m[] = { {"clear-night","klar","clear"}, {"cloudy","bewölkt","cloudy"}, {"fog","Nebel","fog"}, {"hail","Hagel","hail"},
    {"lightning","Gewitter","thunder"}, {"lightning-rainy","Gewitter","thunder"}, {"partlycloudy","wolkig","partly cloudy"}, {"pouring","Starkregen","heavy rain"}, {"rainy","Regen","rain"},
    {"snowy","Schnee","snow"}, {"snowy-rainy","Schneeregen","sleet"}, {"sunny","sonnig","sunny"}, {"windy","windig","windy"}, {"windy-variant","windig","windy"}, {"exceptional","Warnung","warning"} };
  for (auto& e : m) if (!strcmp(e.k, c)) return LT(e.de, e.en);
  return c;
}
static bool lcdYmd(const String& d, struct tm& t) {
  if (d.length() < 10) return false;
  memset(&t, 0, sizeof t);
  t.tm_year = d.substring(0, 4).toInt() - 1900; t.tm_mon = d.substring(5, 7).toInt() - 1; t.tm_mday = d.substring(8, 10).toInt(); t.tm_hour = 12; t.tm_isdst = -1;
  return mktime(&t) != (time_t)-1;
}
static void lcdDayName(const String& d, char* out, size_t n) {
  struct tm t; static const char* de[7] = { "So", "Mo", "Di", "Mi", "Do", "Fr", "Sa" }; static const char* en[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
  if (!lcdYmd(d, t)) { snprintf(out, n, "-"); return; }
  snprintf(out, n, "%s", LT(de[t.tm_wday], en[t.tm_wday]));
}
static void lcdParseWeather(const String& j, TileWx& w) {
  w = TileWx(); w.have = j.length() > 0; w.ok = j.indexOf("\"ok\":true") >= 0;
  if (!w.ok) return;
  int L = j.length();
  snprintf(w.cond, sizeof w.cond, "%s", wgJStr(j, "cond", 0, L).c_str());
  snprintf(w.txt, sizeof w.txt, "%s", lcdWxText(w.cond));
  lcdFmtTemp(w.temp, sizeof w.temp, wgJNum(j, "temp", 0, L));
  int pos = j.indexOf("\"fc\""); if (pos >= 0) pos = j.indexOf('[', pos);
  int a, b, k = 0;
  while (pos >= 0 && w.nfc < 3 && wgNextObj(j, pos, a, b)) {
    if (k++ == 0) continue;                              // heute überspringen
    String hi = wgJNum(j, "hi", a, b), lo = wgJNum(j, "lo", a, b);
    lcdDayName(wgJStr(j, "d", a, b), w.fc[w.nfc].day, sizeof w.fc[0].day);
    char h1[10], l1[10]; lcdFmtTemp(h1, sizeof h1, hi);
    if (lo.length()) { lcdFmtTemp(l1, sizeof l1, lo); snprintf(w.fc[w.nfc].val, sizeof w.fc[0].val, "%s/%s", h1, l1); } else snprintf(w.fc[w.nfc].val, sizeof w.fc[0].val, "%s", h1);
    w.nfc++;
  }
}
static void lcdParseTodo(const String& j, TileTodo& t) {
  t = TileTodo(); t.have = j.length() > 0; t.ok = j.indexOf("\"ok\":true") >= 0;
  if (!t.ok) return;
  t.n = wgJNum(j, "n", 0, j.length()).toInt();
  int p = j.indexOf("\"items\""); if (p >= 0) p = j.indexOf('[', p);
  while (p >= 0 && t.ni < 4) {
    int e = j.indexOf(']', p), q = j.indexOf('"', p);
    if (q < 0 || (e >= 0 && q > e)) break;
    String s = lcdUnq(j, p); if (p < 0) break;
    snprintf(t.items[t.ni++], sizeof t.items[0], "%s", s.c_str());
  }
}
static String lcdBinShort(String s) {
  String l = s; l.toLowerCase();
  int i;
  if ((i = l.indexOf("/ tonne")) >= 0) { s.remove(i, 7); l.remove(i, 7); }
  else if ((i = l.indexOf("/tonne")) >= 0) { s.remove(i, 6); l.remove(i, 6); }
  if ((i = l.indexOf("-wöchentlich")) >= 0) {
    int a = i; while (a > 0 && isDigit(l[a - 1])) a--;
    while (a > 0 && l[a - 1] == ' ') a--;
    s.remove(a, i + String("-wöchentlich").length() - a); l.remove(a, i + String("-wöchentlich").length() - a);
  }
  if ((i = l.indexOf("tonne")) >= 0) s.remove(i, 5);
  s.trim();
  return s;
}
static uint32_t lcdBinCol(String s) {
  s.toLowerCase();
  if (s.indexOf("rest") >= 0) return 0x9aa0a6;
  if (s.indexOf("bio") >= 0) return 0x9a6a35;
  if (s.indexOf("papier") >= 0 || s.indexOf("karton") >= 0) return 0x4a90d9;
  if (s.indexOf("gelb") >= 0 || s.indexOf("sack") >= 0 || s.indexOf("wertstoff") >= 0 || s.indexOf("verpack") >= 0) return 0xe6c229;
  if (s.indexOf("schadstoff") >= 0 || s.indexOf("sonder") >= 0 || s.indexOf("sperr") >= 0) return 0xd9534f;
  return 0xe89a55;
}
static void lcdParseWaste(const String& j, TileWaste& w, const struct tm& now) {
  w = TileWaste(); w.have = j.length() > 0; w.ok = j.indexOf("\"ok\":true") >= 0;
  if (!w.ok) return;
  String d1, d2; String n1[3], n2; int c1 = 0, c2 = 0;
  int pos = j.indexOf("\"ev\""); if (pos >= 0) pos = j.indexOf('[', pos);
  int a, b;
  while (pos >= 0 && wgNextObj(j, pos, a, b)) {
    String d = wgJStr(j, "d", a, b), nm = lcdBinShort(wgJStr(j, "s", a, b));
    if (!d1.length()) d1 = d;
    if (d == d1) { bool dup = false; for (int i = 0; i < c1 && i < 3; i++) if (n1[i] == nm) dup = true; if (!dup) { if (c1 < 3) n1[c1] = nm; c1++; } }
    else { if (!d2.length()) d2 = d; if (d == d2) { if (!c2) n2 = nm; c2++; } }
  }
  if (!d1.length()) { w.empty = true; return; }
  struct tm t0 = now; t0.tm_hour = 12; t0.tm_min = t0.tm_sec = 0; t0.tm_isdst = -1; time_t today = mktime(&t0);
  struct tm te; int dd = 0;
  if (lcdYmd(d1, te)) dd = (int)lroundf((float)(mktime(&te) - today) / 86400.0f);
  char dn[8]; lcdDayName(d1, dn, sizeof dn);
  if (dd <= 0) snprintf(w.when, sizeof w.when, "%s", LT("Heute", "Today"));
  else if (dd == 1) snprintf(w.when, sizeof w.when, "%s", LT("Morgen", "Tomorrow"));
  else if (dd == 2) snprintf(w.when, sizeof w.when, "%s", LT("Übermorgen", "In 2 days"));
  else snprintf(w.when, sizeof w.when, "%s %s.%s.", dn, d1.substring(8, 10).c_str(), d1.substring(5, 7).c_str());
  w.morgen = dd == 1;
  w.nn = c1 < 3 ? c1 : 3;
  for (int i = 0; i < w.nn; i++) { snprintf(w.names[i], sizeof w.names[0], "%s", n1[i].c_str()); w.col[i] = lcdBinCol(n1[i]); }
  if (d2.length() && c1 < 3) {
    char dn2[8]; lcdDayName(d2, dn2, sizeof dn2);
    snprintf(w.next, sizeof w.next, "%s %s.%s. %s%s", dn2, d2.substring(8, 10).c_str(), d2.substring(5, 7).c_str(), n2.c_str(), c2 > 1 ? (String(" +") + String(c2 - 1)).c_str() : "");
  }
}

// Entität auf dem Platz: Titel und Wert wie in der Geräteansicht, ohne Bedienung
static void lcdSlotEntity(UiFb& f, int i) {
  UiDevFace d; memset(&d, 0, sizeof d); d.arc = -1; d.bigCqw = 25; d.bigTop = 35; d.subTop = 66;
  bool pinned = false;
  NOpt* o = dsgSlotE[i].length() ? nFind(dsgSlotE[i]) : nullptr;
  if (o) {
    lcdDevFace(d, *o, 1, 0);
    if (nPin && i == LCD_CENTER) { d.pinMenu = true; d.nOpts = 0; pinned = true; }      // bedienbar: Ring, Knöpfe, Farbkreis und Menü-Knopf bleiben
    else { d.wheel = false; d.knob = false; d.pm = false; d.pill[0] = 0; d.mdir = 0; d.arc = -1; d.nOpts = 0; }
  } else if (dsgSlotE[i].length()) {
    String nm = dsgSlotE[i]; int p = nm.lastIndexOf('.'); if (p >= 0) nm = nm.substring(p + 1); nm.replace('_', ' ');
    snprintf(d.title, sizeof d.title, "%s", nm.c_str()); strcpy(d.big, "-");
  } else snprintf(d.title, sizeof d.title, "%s", LT("Entität wählen", "Pick an entity"));
  if (strlen(d.big) > 7 && d.bigCqw > 15) d.bigCqw = 15;
  if (pinned) {
    lcdHits.n = 0;
    if (nS.confirm) uiDrawConfirm(f, d.title, false, &lcdHits);
    else uiDrawDev(f, d, true, &lcdHits);
  } else uiDrawDevBody(f, d);
}

static void lcdShowSlot(int i, const struct tm& tm) {
  uint8_t ty = dsgSlot[i];
  if (ty == 0) { lcdShowImg(i, 10, 0x100); return; }
  if (!lcdUiOk || !uiF[i].p) { lcdShowImg(i, 10, 0x100); return; }
  const char* name = ty == 3 ? "weather" : ty == 4 ? "todo" : "waste";
  uint32_t h = 2166136261u;
  if (ty == 2) {
    NOpt* o = dsgSlotE[i].length() ? nFind(dsgSlotE[i]) : nullptr;
    h = lcdFnv(h, dsgSlotE[i].c_str());
    if (o) { UiDevFace d; lcdDevFace(d, *o, 1, 0); h = lcdFnv(lcdFnv(lcdFnv(lcdFnv(h, d.title), d.big), d.small), d.sub); h ^= o->unav ? 7 : 0;
      if (nPin && i == LCD_CENTER) { char b[64]; snprintf(b, sizeof b, "P%d|%d|%d|%d|%d|%s|%s|%d", (int)(d.arc * 1000), d.wheel, (int)d.whue, (int)d.wsat, d.wpick, d.pill, d.mlabel, nS.confirm); h = lcdFnv(h, b); } }
  } else {
    if (dsgSlotE[i].length() && millis() >= slotAt[i] && WiFi.status() == WL_CONNECTED && dsState == DS_IDLE && !tpDrag) {
      String j = wgGet(name, dsgSlotE[i], dsgSlotF[i]);
      slotJson[i] = j;
      slotAt[i] = millis() + (j.indexOf("\"ok\":true") >= 0 ? 5000 : 15000);
    }
    h = lcdFnv(lcdFnv(h, dsgSlotE[i].c_str()), slotJson[i].c_str()); h += (uint32_t)tm.tm_yday * 31 + (ty == 5 ? 0 : 0);
  }
  uint32_t sig = 0x80000000u | (h & 0x7FFFFFFFu);
  if (lcdSig[i] == sig) return;
  lcdSig[i] = sig;
  UiFb f; f.p = uiF[i].p; f.amul = 255;
  if (ty == 2) lcdSlotEntity(f, i);
  else {
    const char* title = ty == 3 ? LT("Wetter", "Weather") : ty == 4 ? LT("Einkaufsliste", "Shopping list") : LT("Müll", "Waste");
    const char* noEnt = dsgSlotE[i].length() ? nullptr : LT("Entität im Designer wählen", "Pick an entity in the designer");
    if (ty == 3) { static TileWx w; lcdParseWeather(slotJson[i], w); uiDrawWeather(f, w, title, noEnt); }
    else if (ty == 4) { static TileTodo t; lcdParseTodo(slotJson[i], t); uiDrawTodo(f, t, title, noEnt); }
    else { static TileWaste w; lcdParseWaste(slotJson[i], w, tm); uiDrawWaste(f, w, title, noEnt); }
  }
  lcdPushFb(i);
}
// Ist die Entität in der Mitte bedienbar (Lampe, Schalter, Heizung)? Dann zeigt nS auf sie und die Mitte nimmt Berührungen entgegen
static void lcdPinSync() {
  bool was = nPin; nPin = false;
  if (dsgKind != 0 && dsgOk && lcdUiOk && dsgSlot[LCD_CENTER] == 2 && dsgSlotE[LCD_CENTER].length() && !nHome.empty()) {
    for (size_t a = 0; a < nHome.size() && !nPin; a++) for (size_t b = 0; b < nHome[a].rooms.size() && !nPin; b++)
      for (size_t c = 0; c < nHome[a].rooms[b].opts.size(); c++) {
        const NOpt& o = nHome[a].rooms[b].opts[c];
        if (o.e == dsgSlotE[LCD_CENTER] && (o.t == NT_LIGHT || o.t == NT_ONOFF || o.t == NT_CLIMATE)) { nS.fl = a; nS.room = b; nS.opt = c; nPin = true; break; }
      }
  }
  if (was && !nPin) { lcdHits.n = 0; nS.confirm = false; }
  if (nPin && millis() - nS.last > 30000) { nLeaveCol(); nS.confirm = false; }     // Farbkreis/Rückfrage nach 30 s ohne Berührung verlassen
}
// Zustände der Entitäten auf den Plätzen von Zeit zu Zeit holen (nur in der Uhr-Ansicht)
static void lcdSlotPoll() {
  bool any = false;
  for (int i = 0; i < LCD_COUNT; i++) if (dsgSlot[i] == 2 && dsgSlotE[i].length() && nFind(dsgSlotE[i])) any = true;
  if (!any || millis() < slotPollAt || tpDrag || dsState != DS_IDLE) return;
  if (WiFi.status() != WL_CONNECTED) { slotPollAt = millis() + 5000; return; }
  nPoll();
  slotPollAt = millis() + (nError.length() ? 15000 : 20000);
}

#define LCD_REFRESH_MS 1000
static void lcdRefreshStep() {
  static uint32_t at = 0; static int k = 0;
  if (millis() - at < LCD_REFRESH_MS) return;
  at = millis();
  if (dsState != DS_IDLE || tpDrag) return;
  int i = k; k = (k + 1) % LCD_COUNT;
  if (i == LCD_CENTER && lcdSig[i] == 0x400) return;    // Hinweis in der Mitte nicht wegwischen
  lcdSig[i] = 0;                                        // lcdShowImg/lcdShowChar zeichnen dann das ganze Bild neu
}

inline void lcdTick(const char* fw) {
  if (!lcdUp) return;
  if (lcdDesignDirty && lcdUiOk && millis() - lcdDesignAt > 2500) { dsgLoad(); for (int i = 0; i < LCD_COUNT; i++) lcdSig[i] = 0; }

  lcdTouchStep(false);
  if (alActive >= 0 && millis() > alUntil) alEnd();
  if (lcdAlOn && (alActive < 0 || lcdAlId != alId)) lcdAlertEnd();     // beendet, geschlossen oder durch ein neues Ereignis abgelöst
  if (!lcdAlOn && alActive >= 0 && lcdUiOk && lcdAlSkip != alId && dsState == DS_IDLE && !tpDrag && !lcdAlertBegin()) lcdAlSkip = alId;
  if (lcdAlOn) { lcdAlertStep(); return; }
  lcdDragService();
  if (nS.mode == 0) lcdUpg = 0;
  if (lcdQ12On && dsState != DS_H) lcdSetFmt(false);    // nach dem Wischen wieder volle Farbtiefe

  if (nS.mode != 0) {
    nTick();                                            // nach 30 s ohne Berührung zurück zur Uhr
    if (nS.mode != 0 && !tpDrag && dsState == DS_IDLE && millis() >= lcdNextPoll) lcdPollHa();
  }

  if (nS.mode == 0 || nHome.empty()) { lcdRenderClock(fw); return; }
  if (dsState == DS_H || dsState == DS_V) return;       // während des Mitziehens zeichnet nur die Animation
  lcdRenderMenu();
  if (dsState == DS_IDLE && !tpDrag && millis() - lcdTouchAt > 150) {
    if (lcdUpg) {                                       // eines der in 12 Bit stehenden Displays in voller Farbtiefe nachschicken
      for (int i = 0; i < LCD_COUNT; i++) if (lcdUpg & (1u << i)) { lcdUpg &= ~(1u << i); if (lcdSig[i] != 0) lcdPushFb(i); break; }
    } else if (millis() - lcdTouchAt > 250) lcdPrefetch();
  }
}

// Einstellungen der Animation abfragen/ändern (für /api/lcdopt); -1 = unverändert
inline String lcdOptText(int hw, int vs, int vinv, int q = -1) {
  if (hw >= 0) lcdHwScroll = hw != 0;
  if (vs >= 0) lcdVsMode = vs ? 1 : 0;
  if (vinv >= 0) lcdVInv = vinv != 0;
  if (q >= 0) lcdQ12 = q != 0;
  String o;
  o += "hw (Hardware-Bildlauf senkrecht) = " + String(lcdHwScroll ? 1 : 0) + "\n";
  o += "vs (Bildlaufbereich 0 = 0/240/0, 1 = 0/240/80) = " + String(lcdVsMode) + "\n";
  o += "vinv (Etagenrichtung umkehren) = " + String(lcdVInv ? 1 : 0) + "\n";
  o += "q (12 Bit Farbe beim waagerechten Wischen) = " + String(lcdQ12 ? 1 : 0) + "\n";
  o += "Wischbild gesendet (zuletzt, alle fünf) = " + String(lcdFrameBytes / 1024.0f, 1) + " KB\n";
  o += "Karte zeichnen (zuletzt) = " + String(lcdRenderUs / 1000.0f, 1) + " ms\n";
  o += "Display füllen (zuletzt) = " + String(lcdPushUs / 1000.0f, 1) + " ms\n";
  o += "Anfasser-Bild (zuletzt, ohne Karte zeichnen) = " + String(lcdDragUs / 1000.0f, 1) + " ms, gesendet " + String(lcdDragBytes / 1024.0f, 1) + " KB\n";
  o += "Wischbild waagerecht bzw. Ersatz senkrecht, alle fünf (zuletzt) = " + String(lcdFrameMs) + " ms\n";
  o += "Hardware-Schritt senkrecht, alle fünf (zuletzt) = " + String(lcdVStepMs) + " ms\n";
  o += "Fehlablesungen des Touch-Chips = " + String(tpZCount) + "\n";
  o += "freier PSRAM = " + String((unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024)) + " KB\n";
  return o;
}
#endif
