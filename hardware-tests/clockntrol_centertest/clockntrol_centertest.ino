// ============================================================
//  Clock'n'Trol – Mitte-Test: läuft das Touch-Display bei verschiedenen SPI-Takten?
//  Board: ESP32-S3 N16R8, gleiche Einstellungen wie clockntrol_hwtest
//
//  Aufbau wie im CS-Scan, der die Mitte zum Laufen gebracht hat:
//    - alle CS-Leitungen sofort auf HIGH
//    - die vier äußeren Displays werden zuerst initialisiert (10 MHz)
//    - die Mitte (CS 10) wird zuletzt initialisiert
//  Danach wechselt der Takt der Mitte in Schleife: 10, 4, 20, 27 MHz, je 3 Sekunden.
//  Die Mitte zeigt "n MHz". Display 1 (links) zeigt "Takt n MHz" (= der gerade
//  getestete Takt). Merk dir, bei welchen Takten die Mitte etwas anzeigt.
// ============================================================
#include <Arduino_GFX_Library.h>

#define PIN_SCK      12
#define PIN_MOSI     11
#define PIN_LCD_DC    9
#define PIN_LCD_RST   8
#define PIN_LCD_BL   18
#define CS_CENTER    10

static const int8_t  OUTER_CS[4]    = { 17, 16, 15, 14 };     // Displays 1, 2, 4, 5 (links nach rechts)
static const char    OUTER_LABEL[4] = { '1', '2', '4', '5' };
static const uint32_t SPEEDS[] = { 10000000, 4000000, 20000000, 27000000 };
#define SPEED_COUNT (sizeof(SPEEDS) / sizeof(SPEEDS[0]))

#define BLACK 0x0000
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

Arduino_GFX *outer[4];

void centerText(Arduino_GFX *g, const char *s, int y, uint8_t size, uint16_t fg) {
  int16_t x1, y1; uint16_t w, h;
  g->setTextSize(size);
  g->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  g->setTextColor(fg, BLACK);
  g->setCursor((240 - (int)w) / 2, y);
  g->print(s);
}

void setup() {
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);

  for (int i = 0; i < 4; i++) { pinMode(OUTER_CS[i], OUTPUT); digitalWrite(OUTER_CS[i], HIGH); }
  pinMode(CS_CENTER, OUTPUT); digitalWrite(CS_CENTER, HIGH);

  pinMode(PIN_LCD_RST, OUTPUT);
  digitalWrite(PIN_LCD_RST, HIGH); delay(50);
  digitalWrite(PIN_LCD_RST, LOW);  delay(50);
  digitalWrite(PIN_LCD_RST, HIGH); delay(150);

  for (int i = 0; i < 4; i++) {
    Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_LCD_DC, OUTER_CS[i], PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED, FSPI);
    outer[i] = new Arduino_GC9A01(bus, GFX_NOT_DEFINED, 0, true);
    outer[i]->begin(10000000);
    outer[i]->fillScreen(BLACK);
    char s[2] = { OUTER_LABEL[i], 0 };
    centerText(outer[i], s, 70, 8, rgb(120, 230, 120));
  }
}

void loop() {
  for (unsigned k = 0; k < SPEED_COUNT; k++) {
    uint32_t speed = SPEEDS[k];
    char line[24];

    snprintf(line, sizeof line, "Takt %u MHz", (unsigned)(speed / 1000000));
    outer[0]->fillRect(10, 150, 220, 24, BLACK);
    centerText(outer[0], line, 154, 2, rgb(255, 200, 60));

    Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_LCD_DC, CS_CENTER, PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED, FSPI);
    Arduino_GFX *g = new Arduino_GC9A01(bus, GFX_NOT_DEFINED, 0, true);
    g->begin(speed);
    g->fillScreen(BLACK);
    snprintf(line, sizeof line, "%u", (unsigned)(speed / 1000000));
    centerText(g, line, 70, 9, rgb(80, 220, 235));
    centerText(g, "MHz", 160, 3, rgb(200, 200, 210));

    delay(3000);
  }
}
