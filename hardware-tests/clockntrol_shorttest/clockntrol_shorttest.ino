// ============================================================
//  Clock'n'Trol – Brücken-Test: hängen zwei Leitungen auf der Platine zusammen?
//  Board: ESP32-S3 N16R8, gleiche Einstellungen wie clockntrol_hwtest
//
//  Beim Start werden alle Signalleitungen paarweise geprüft:
//    GPIO 4, 5, 6, 7 (Touch), 8 (RST), 9 (DC), 10 (CS Mitte), 11 (DIN), 12 (CLK),
//    14, 15, 16, 17 (CS der anderen Displays), 18 (Backlight Mitte).
//  Pro Pin wird einmal LOW und einmal HIGH getrieben, alle anderen lesen mit.
//  Das Ergebnis erscheint danach auf Display 1 (links, CS 17):
//    - "Keine Bruecken": nichts hängt zusammen
//    - "10-16": GPIO 10 und GPIO 16 sind miteinander verbunden
//    - "LOW: 7": GPIO 7 liegt dauerhaft auf LOW (GND-Schluss oder Pulldown im Modul)
//    - "HIGH: 4 5": diese Pins liegen trotz Pulldown auf HIGH (3V3-Schluss oder Pullup im Modul,
//      bei GPIO 4 und 5 sind Pullups des Touch-Moduls normal)
//  Zum Wiederholen: RESET am Board drücken. Der Test dauert nur Sekundenbruchteile.
//  Bitte die Platine dabei nicht berühren.
// ============================================================
#include <Arduino_GFX_Library.h>

#define PIN_SCK      12
#define PIN_MOSI     11
#define PIN_LCD_DC    9
#define PIN_LCD_RST   8
#define PIN_LCD_BL   18
#define CS_OUT       17          // Display 1 gibt das Ergebnis aus

static const int8_t PINS[] = { 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17, 18 };
#define NP ((int)(sizeof(PINS) / sizeof(PINS[0])))

bool baseUp[NP], baseDown[NP];
bool bridge[NP][NP];

#define BLACK 0x0000
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

void allInput(uint8_t mode) { for (int i = 0; i < NP; i++) pinMode(PINS[i], mode); }

void runTest() {
  allInput(INPUT_PULLUP);   delay(5);
  for (int i = 0; i < NP; i++) baseUp[i] = digitalRead(PINS[i]);
  allInput(INPUT_PULLDOWN); delay(5);
  for (int i = 0; i < NP; i++) baseDown[i] = digitalRead(PINS[i]);

  // Test 1: ein Pin zieht LOW, alle anderen mit Pullup lesen mit
  for (int a = 0; a < NP; a++) {
    allInput(INPUT_PULLUP);
    pinMode(PINS[a], OUTPUT);
    digitalWrite(PINS[a], LOW);
    delayMicroseconds(300);
    for (int b = 0; b < NP; b++) {
      if (b == a) continue;
      if (baseUp[b] && !digitalRead(PINS[b])) { bridge[a][b] = true; bridge[b][a] = true; }
    }
  }
  // Test 2: ein Pin treibt HIGH, alle anderen mit Pulldown lesen mit
  for (int a = 0; a < NP; a++) {
    allInput(INPUT_PULLDOWN);
    pinMode(PINS[a], OUTPUT);
    digitalWrite(PINS[a], HIGH);
    delayMicroseconds(300);
    for (int b = 0; b < NP; b++) {
      if (b == a) continue;
      if (!baseDown[b] && digitalRead(PINS[b])) { bridge[a][b] = true; bridge[b][a] = true; }
    }
  }
  allInput(INPUT);
}

void centerText(Arduino_GFX *g, const char *s, int y, uint8_t size, uint16_t fg) {
  int16_t x1, y1; uint16_t w, h;
  g->setTextSize(size);
  g->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  g->setTextColor(fg, BLACK);
  g->setCursor((240 - (int)w) / 2, y);
  g->print(s);
}

void setup() {
  runTest();

  // Ergebnis auf Display 1 ausgeben
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);
  pinMode(CS_OUT, OUTPUT); digitalWrite(CS_OUT, HIGH);
  pinMode(PIN_LCD_RST, OUTPUT);
  digitalWrite(PIN_LCD_RST, HIGH); delay(50);
  digitalWrite(PIN_LCD_RST, LOW);  delay(50);
  digitalWrite(PIN_LCD_RST, HIGH); delay(150);

  Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_LCD_DC, CS_OUT, PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED, FSPI);
  Arduino_GFX *g = new Arduino_GC9A01(bus, GFX_NOT_DEFINED, 0, true);
  g->begin(10000000);
  g->fillScreen(BLACK);

  centerText(g, "Bruecken-Test", 28, 2, rgb(200, 200, 210));

  // Brücken sammeln, je zwei Paare pro Zeile
  char pairs[40][8];
  int np = 0;
  for (int a = 0; a < NP; a++)
    for (int b = a + 1; b < NP; b++)
      if (bridge[a][b] && np < 40) snprintf(pairs[np++], sizeof pairs[0], "%d-%d", PINS[a], PINS[b]);

  int y = 54;
  if (np == 0) {
    centerText(g, "Keine Bruecken", y, 2, rgb(120, 230, 120));
  } else {
    char line[32];
    for (int k = 0; k < np && y < 120; k += 2) {
      if (k + 1 < np) snprintf(line, sizeof line, "%s  %s", pairs[k], pairs[k + 1]);
      else            snprintf(line, sizeof line, "%s", pairs[k]);
      centerText(g, line, y, 2, rgb(255, 90, 90));
      y += 22;
    }
  }

  // Pins, die dauerhaft auf LOW liegen (GND-Schluss oder Pulldown im Modul)
  char low[48] = "LOW:";
  bool anyLow = false;
  for (int i = 0; i < NP; i++) {
    if (!baseUp[i]) {
      char t[8]; snprintf(t, sizeof t, " %d", PINS[i]);
      strncat(low, t, sizeof low - strlen(low) - 1);
      anyLow = true;
    }
  }
  if (anyLow) centerText(g, low, 134, strlen(low) > 16 ? 1 : 2, rgb(255, 190, 60));
  else        centerText(g, "LOW: keiner", 134, 2, rgb(120, 230, 120));

  // Pins, die trotz Pulldown auf HIGH liegen (3V3-Schluss oder Pullup im Modul)
  char high[48] = "HIGH:";
  bool anyHigh = false;
  for (int i = 0; i < NP; i++) {
    if (baseDown[i]) {
      char t[8]; snprintf(t, sizeof t, " %d", PINS[i]);
      strncat(high, t, sizeof high - strlen(high) - 1);
      anyHigh = true;
    }
  }
  if (anyHigh) centerText(g, high, 160, strlen(high) > 16 ? 1 : 2, rgb(255, 190, 60));
  else         centerText(g, "HIGH: keiner", 160, 2, rgb(120, 230, 120));
}

void loop() {
  delay(1000);
}
