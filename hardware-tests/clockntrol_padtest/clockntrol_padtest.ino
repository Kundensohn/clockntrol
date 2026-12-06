// ============================================================
//  Clock'n'Trol – Pad-Test: wie niederohmig hängen Leitungen nach GND?
//  Board: ESP32-S3 N16R8, gleiche Einstellungen wie clockntrol_hwtest
//
//  Beide Stecker des Mitte-Moduls müssen DRAN sein. Danach RESET drücken.
//
//  Messung: interner Pullup (ca. 45 kOhm) gegen die Leitung, Spannung per ADC.
//  Aus der Spannung wird der Widerstand der Leitung nach GND geschätzt.
//  Referenz sind die offenen CS-Leitungen 14, 15, 16 (ohne Last = volle Spannung).
//
//  Anzeige auf Display 1 (links, CS 17), pro Zeile: Pin, Spannung in mV, Widerstand nach GND
//    10  = CS der Mitte   14, 15, 16 = Referenz (CS der anderen)
//    4, 5, 6, 7 = Touch SDA, SCL, INT, RST
//  Zeile "ref": höchste Spannung der Referenz-Pins (soll nahe 3000 mV liegen).
//    "Pullup aus?" heisst: der Pullup war beim ADC-Lesen nicht aktiv, Messung ungültig.
//  Zeile "H10:abcd": GPIO 10 wird mit Treiberstärke 0..3 auf HIGH getrieben und zurückgelesen.
//    1 = CS lässt sich auf HIGH halten, 0 = Leitung wird vom Modul nach unten gezogen.
//  Zum Wiederholen: RESET am Board drücken.
// ============================================================
#include <Arduino_GFX_Library.h>
#include "driver/gpio.h"

#define PIN_SCK      12
#define PIN_MOSI     11
#define PIN_LCD_DC    9
#define PIN_LCD_RST   8
#define PIN_LCD_BL   18
#define CS_OUT       17          // Display 1 gibt das Ergebnis aus

// Index 0 = CS Mitte, 1..3 = Referenz (offene CS), danach Touch
static const int8_t SHOW[] = { 10, 14, 15, 16, 4, 5, 6, 7 };
#define NS ((int)(sizeof(SHOW) / sizeof(SHOW[0])))

#define BLACK 0x0000
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// Spannung an einem Pin mit aktivem Pullup (Mittel aus 16 Messungen)
int readMv(int pin) {
  analogReadMilliVolts(pin);                              // ADC auf dem Pin einrichten (kann den Pullup abschalten)
  gpio_set_pull_mode((gpio_num_t)pin, GPIO_PULLUP_ONLY);  // Pullup danach wieder einschalten
  delay(5);
  analogReadMilliVolts(pin);
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) { sum += analogReadMilliVolts(pin); delay(1); }
  return (int)(sum / 16);
}

float estimateKOhm(int v, int vref) {
  if (vref - v < 25) return 999.0f;
  return 45.0f * v / (float)(vref - v);
}

void formatKOhm(float rk, char *out, size_t n) {
  if (rk >= 99.5f)    snprintf(out, n, ">99k");
  else if (rk < 10.0f) snprintf(out, n, "%.1fk", rk);
  else                 snprintf(out, n, "%dk", (int)(rk + 0.5f));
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
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  // 1) Spannungen messen
  int mv[NS];
  for (int i = 0; i < NS; i++) mv[i] = readMv(SHOW[i]);
  int vref = max(mv[1], max(mv[2], mv[3]));

  // 2) Lässt sich GPIO 10 (CS Mitte) auf HIGH treiben? Bei vier Treiberstärken zurücklesen.
  int hold[4];
  for (int c = 0; c < 4; c++) {
    gpio_reset_pin(GPIO_NUM_10);
    gpio_set_direction(GPIO_NUM_10, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_drive_capability(GPIO_NUM_10, (gpio_drive_cap_t)c);
    gpio_set_level(GPIO_NUM_10, 1);
    delay(3);
    hold[c] = gpio_get_level(GPIO_NUM_10);
  }
  gpio_set_level(GPIO_NUM_10, 0);
  gpio_set_direction(GPIO_NUM_10, GPIO_MODE_INPUT);
  gpio_set_pull_mode(GPIO_NUM_10, GPIO_FLOATING);

  // Die anderen CS-Leitungen ruhig stellen, damit die übrigen Displays nicht mithören
  const int quiet[] = { 14, 15, 16 };
  for (int k = 0; k < 3; k++) { pinMode(quiet[k], OUTPUT); digitalWrite(quiet[k], HIGH); }

  // 3) Ergebnis auf Display 1 ausgeben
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

  centerText(g, "Pad-Test", 14, 2, rgb(200, 200, 210));

  char line[24], rs[8];
  int y = 34;
  for (int i = 0; i < NS; i++) {
    float rk = estimateKOhm(mv[i], vref);
    formatKOhm(rk, rs, sizeof rs);
    snprintf(line, sizeof line, "%2d:%4d %s", SHOW[i], mv[i], rs);
    uint16_t col = rgb(200, 200, 210);
    if (i == 0) col = (rk < 1.0f) ? rgb(255, 80, 80) : (rk < 15.0f) ? rgb(255, 190, 60) : rgb(120, 230, 120);
    centerText(g, line, y, 2, col);
    y += 18;
  }

  if (vref < 1500) {
    centerText(g, "Pullup aus?", 180, 2, rgb(255, 80, 80));
  } else {
    snprintf(line, sizeof line, "ref %d", vref);
    centerText(g, line, 180, 2, rgb(150, 150, 160));
  }
  snprintf(line, sizeof line, "H10:%d%d%d%d", hold[0], hold[1], hold[2], hold[3]);
  bool allHigh = hold[0] && hold[1] && hold[2] && hold[3];
  centerText(g, line, 198, 2, allHigh ? rgb(120, 230, 120) : rgb(255, 80, 80));
}

void loop() {
  delay(1000);
}
