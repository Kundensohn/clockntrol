// ============================================================
//  Clock'n'Trol – Stör-Test für die Mitte (Touch-Display, CS 10)
//  Board: ESP32-S3 N16R8, gleiche Einstellungen wie clockntrol_hwtest
//
//  Die Mitte wird frisch initialisiert und zeigt dann einen Buchstaben mit
//  Farbbalken. Danach läuft 6 Sekunden lang genau eine Störquelle, ohne dass die
//  Mitte noch einmal beschrieben wird. Bleibt das Bild stehen oder nicht?
//
//    A  nichts (Kontrolle)
//    B  Bus bewegt sich (CLK/DIN/DC mit 20 MHz), aber kein Display ist ausgewählt
//    C  Display 1 (links) wird mit Farben vollgeschrieben
//    D  nur die CS-Leitungen 17, 16, 15, 14 wackeln, ohne Takt
//
//  Danach geht es mit A von vorn los. Merk dir, bei welchem Buchstaben die Mitte
//  dunkel wird oder Streifen bekommt.
// ============================================================
#include <Arduino_GFX_Library.h>

#define PIN_SCK      12
#define PIN_MOSI     11
#define PIN_LCD_DC    9
#define PIN_LCD_RST   8
#define PIN_LCD_BL   18
#define CS_CENTER    10
#define CS_DUMMY     21          // nichts angeschlossen: Bus-Verkehr ohne ausgewähltes Display
#define LCD_SPI_HZ   20000000

static const int8_t OUTER_CS[4] = { 17, 16, 15, 14 };   // Displays 1, 2, 4, 5 (links nach rechts)
static const char   OUTER_LABEL[4] = { '1', '2', '4', '5' };

#define BLACK 0x0000
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
const uint16_t BARS[8] = { rgb(255, 0, 0), rgb(255, 128, 0), rgb(255, 255, 0), rgb(0, 255, 0),
                           rgb(0, 255, 255), rgb(0, 0, 255), rgb(255, 0, 255), rgb(255, 255, 255) };

Arduino_GFX *outer[4];
Arduino_GFX *dummy;

void centerText(Arduino_GFX *g, const char *s, int y, uint8_t size, uint16_t fg) {
  int16_t x1, y1; uint16_t w, h;
  g->setTextSize(size);
  g->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  g->setTextColor(fg, BLACK);
  g->setCursor((240 - (int)w) / 2, y);
  g->print(s);
}

void showCenter(char mode) {
  Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_LCD_DC, CS_CENTER, PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED, FSPI);
  Arduino_GFX *g = new Arduino_GC9A01(bus, GFX_NOT_DEFINED, 0, true);
  g->begin(LCD_SPI_HZ);
  g->fillScreen(BLACK);
  char s[2] = { mode, 0 };
  centerText(g, s, 40, 9, rgb(80, 220, 235));
  for (int b = 0; b < 8; b++) g->fillRect(40 + b * 20, 150, 20, 40, BARS[b]);
}

void setup() {
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);

  for (int i = 0; i < 4; i++) { pinMode(OUTER_CS[i], OUTPUT); digitalWrite(OUTER_CS[i], HIGH); }
  pinMode(CS_CENTER, OUTPUT); digitalWrite(CS_CENTER, HIGH);
  pinMode(CS_DUMMY, OUTPUT);  digitalWrite(CS_DUMMY, HIGH);

  pinMode(PIN_LCD_RST, OUTPUT);
  digitalWrite(PIN_LCD_RST, HIGH); delay(50);
  digitalWrite(PIN_LCD_RST, LOW);  delay(50);
  digitalWrite(PIN_LCD_RST, HIGH); delay(150);

  for (int i = 0; i < 4; i++) {
    Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_LCD_DC, OUTER_CS[i], PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED, FSPI);
    outer[i] = new Arduino_GC9A01(bus, GFX_NOT_DEFINED, 0, true);
    outer[i]->begin(LCD_SPI_HZ);
    outer[i]->fillScreen(BLACK);
    char s[2] = { OUTER_LABEL[i], 0 };
    centerText(outer[i], s, 70, 8, rgb(120, 230, 120));
  }

  // Bus-Objekt mit unbelegtem CS-Pin: bewegt CLK, DIN und DC, wählt aber kein Display aus
  Arduino_DataBus *dbus = new Arduino_ESP32SPI(PIN_LCD_DC, CS_DUMMY, PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED, FSPI);
  dummy = new Arduino_GC9A01(dbus, GFX_NOT_DEFINED, 0, true);
  dummy->begin(LCD_SPI_HZ);
}

void runMode(char mode, uint32_t ms) {
  uint32_t t0 = millis();
  uint16_t c = 0;
  const uint16_t cols[4] = { rgb(255, 0, 0), rgb(0, 255, 0), rgb(0, 0, 255), rgb(255, 255, 255) };
  switch (mode) {
    case 'A':
      delay(ms);
      break;
    case 'B':
      while (millis() - t0 < ms) { dummy->fillScreen(cols[c++ & 3]); }
      break;
    case 'C':
      while (millis() - t0 < ms) { outer[0]->fillScreen(cols[c++ & 3]); }
      break;
    case 'D':
      while (millis() - t0 < ms) {
        for (int i = 0; i < 4; i++) { digitalWrite(OUTER_CS[i], LOW); delayMicroseconds(5); digitalWrite(OUTER_CS[i], HIGH); delayMicroseconds(5); }
      }
      break;
  }
}

void loop() {
  const char modes[] = { 'A', 'B', 'C', 'D' };
  for (int k = 0; k < 4; k++) {
    showCenter(modes[k]);
    delay(1500);                 // Bild steht, erst dann beginnt die Störquelle
    runMode(modes[k], 6000);
    delay(500);
  }
}
