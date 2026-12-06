// ============================================================
//  Clock'n'Trol – CS-Scan: an welchem GPIO hängt der CS-Draht des Touch-Displays?
//  Board: ESP32-S3 N16R8, gleiche Einstellungen wie clockntrol_hwdiag
//
//  Die vier äußeren Displays haben ihre CS-Leitungen fest an 14, 15, 16, 17.
//  Sie werden einmal initialisiert und zeigen dann "1", "2", "4", "5".
//  Danach probiert der Sketch nacheinander andere GPIOs als CS für das
//  Touch-Display aus (Pause je 2,5 s) und schreibt dabei die GPIO-Nummer:
//    - Display 1 zeigt immer "Teste GPIO n" (= der gerade probierte Pin).
//    - Das Touch-Display zeigt "GPIO n", sobald der richtige Pin dran ist.
//  Merk dir die Nummer, die auf dem Touch-Display erscheint.
//  Der Scan läuft in Schleife, Takt 10 MHz.
//  Bleibt das Touch-Display die ganze Zeit weiß gestreift, empfängt es auf
//  keinem Pin etwas: dann liegt es an CLK, DIN, DC, Reset oder Strom.
// ============================================================
#include <Arduino_GFX_Library.h>

#define PIN_SCK      12
#define PIN_MOSI     11
#define PIN_LCD_DC    9
#define PIN_LCD_RST   8
#define PIN_LCD_BL   18

static const int8_t OUTER_CS[4]  = { 14, 15, 16, 17 };     // Displays 1, 2, 4, 5
static const char   OUTER_LABEL[4] = { '1', '2', '4', '5' };
// Kandidaten für den CS des Touch-Displays (Soll: 10). Nicht dabei: 8, 9, 11, 12 (Daten),
// 14-17 (äußere Displays), 18 (Backlight), 0/3/45/46 (Strapping), 19/20 (USB),
// 26-37 (Flash/PSRAM), 43/44 (UART).
static const int8_t CAND[] = { 10, 1, 2, 4, 5, 6, 7, 13, 21, 38, 39, 40, 41, 42, 47, 48 };
#define CAND_COUNT (sizeof(CAND) / sizeof(CAND[0]))

#define BLACK 0x0000
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

Arduino_GFX *outer[4];
Arduino_GFX *first;          // = outer[0]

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

  // Alle CS-Leitungen der äußeren Displays sofort auf HIGH, damit sie beim Scan nicht mithören
  for (int i = 0; i < 4; i++) { pinMode(OUTER_CS[i], OUTPUT); digitalWrite(OUTER_CS[i], HIGH); }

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
  first = outer[0];
}

void loop() {
  for (unsigned k = 0; k < CAND_COUNT; k++) {
    int8_t p = CAND[k];

    // Anzeige auf Display 1: welcher Pin wird gerade probiert
    char line[24];
    snprintf(line, sizeof line, "Teste GPIO %d", p);
    first->fillRect(20, 150, 200, 24, BLACK);
    centerText(first, line, 154, 2, rgb(255, 200, 60));

    // Touch-Display: Bus mit diesem Pin als CS, initialisieren, Nummer schreiben
    Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_LCD_DC, p, PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED, FSPI);
    Arduino_GFX *g = new Arduino_GC9A01(bus, GFX_NOT_DEFINED, 0, true);
    g->begin(10000000);
    g->fillScreen(BLACK);
    centerText(g, "GPIO", 50, 4, rgb(200, 200, 210));
    snprintf(line, sizeof line, "%d", p);
    centerText(g, line, 100, 9, rgb(80, 220, 235));

    delay(2500);
  }
  first->fillRect(20, 150, 200, 24, BLACK);
  centerText(first, "Scan Ende", 154, 2, rgb(255, 140, 200));
  delay(1500);
}
