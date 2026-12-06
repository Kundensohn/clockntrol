// ============================================================
//  Clock'n'Trol – Hardware-Test: bis zu 5 Displays (GC9A01) + Touch (CST816)
//  Board: ESP32-S3 N16R8
//
//  Arduino IDE:
//    Board                ESP32S3 Dev Module
//    Flash Size           16MB (128Mb)
//    PSRAM                OPI PSRAM
//    Partition Scheme     16M Flash (3MB APP/9.9MB FATFS)
//  Bibliothek:  "GFX Library for Arduino" (moononournation)
//
//  Alle Displays teilen sich diese Leitungen:
//    VCC -> 3V3   GND -> GND   DIN/SDA/MOSI -> 11   CLK/SCL/SCLK -> 12
//    DC -> 9      RST -> 8     BL -> 3V3 (nur am Touch-Display: GPIO 18)
//  Jedes Display hat eine eigene CS-Leitung, von links nach rechts:
//    Display 1 -> GPIO 17,  Display 2 -> 16,  MITTE (Touch) -> 10,
//    Display 4 -> 15,       Display 5 -> 14
//  Touch (nur Mitte):  TP_SDA -> 4   TP_SCL -> 5   TP_INT -> 6   TP_RST -> 7
//
//  Was du siehst:
//    1. Alle angeschlossenen Displays wechseln Rot, Grün, Blau, Weiß.
//    2. Vier Sekunden lang zeigt jedes Display seine Position 1 bis 5 (von links).
//    3. Danach zählen die vier äußeren Displays zusammen Sekunden hoch (4 Ziffern).
//       Die Mitte zeigt den Status und beim Berühren einen Punkt mit Koordinaten.
//  Nicht angeschlossene Displays bleiben einfach dunkel.
// ============================================================
#include <Arduino_GFX_Library.h>
#include <Wire.h>

// ---- Pins (müssen zu hardware.h der Firmware passen) ----
#define PIN_SCK      12
#define PIN_MOSI     11
#define PIN_LCD_DC    9
#define PIN_LCD_RST   8
#define PIN_LCD_BL   18
#define PIN_TP_SDA    4
#define PIN_TP_SCL    5
#define PIN_TP_INT    6
#define PIN_TP_RST    7

#define LCD_COUNT     5
#define LCD_CENTER    2
#define LCD_SPI_HZ    20000000   // 40 MHz (Bibliotheks-Standard) war auf dem Aufbau zu schnell, 27 MHz sauber
static const int8_t LCD_CS[LCD_COUNT] = { 17, 16, 10, 15, 14 };   // links nach rechts

#define TP_ADDR       0x15       // CST816 liegt immer auf 0x15

Arduino_GFX *lcd[LCD_COUNT];

uint8_t  tpChip = 0;
bool     tpFound = false;
uint32_t lastReport = 0;
int      lastX = -1, lastY = -1;
uint32_t fillUs = 0;
uint32_t startMs = 0;
int      lastDigits[4] = { -1, -1, -1, -1 };

uint16_t col(uint8_t r, uint8_t g, uint8_t b) { return lcd[LCD_CENTER]->color565(r, g, b); }

// ---------------- Touch ----------------
bool tpWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(TP_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool tpReadRegs(uint8_t reg, uint8_t *buf, size_t n) {
  Wire.beginTransmission(TP_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)TP_ADDR, (size_t)n) != n) return false;
  for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

void tpInit() {
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, LOW);  delay(10);
  digitalWrite(PIN_TP_RST, HIGH); delay(60);
  Wire.begin(PIN_TP_SDA, PIN_TP_SCL, 400000);
  tpFound = tpWrite(0xFE, 0x01);          // Auto-Standby aus, sonst antwortet der Chip nach 2 s nicht mehr
  uint8_t id = 0;
  if (tpReadRegs(0xA7, &id, 1)) tpChip = id;
  else tpFound = false;
}

bool tpTouch(int &x, int &y) {
  uint8_t b[6];
  if (!tpReadRegs(0x01, b, 6)) return false;
  if ((b[1] & 0x0F) == 0) return false;
  x = ((b[2] & 0x0F) << 8) | b[3];
  y = ((b[4] & 0x0F) << 8) | b[5];
  return true;
}

// ---------------- Zeichnen ----------------
void centerText(Arduino_GFX *g, const char *s, int y, uint8_t size, uint16_t color) {
  int16_t x1, y1; uint16_t w, h;
  g->setTextSize(size);
  g->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  g->setTextColor(color);
  g->setCursor((240 - (int)w) / 2, y);
  g->print(s);
}

void bigDigit(int idx, char c, uint16_t color) {
  char s[2] = { c, 0 };
  lcd[idx]->fillScreen(col(0, 0, 0));
  centerText(lcd[idx], s, 84, 10, color);
}

void drawCenterStatus() {
  Arduino_GFX *g = lcd[LCD_CENTER];
  size_t flashMB = ESP.getFlashChipSize() / (1024 * 1024);
  size_t psramMB = ESP.getPsramSize() / (1024 * 1024);
  char line[40];
  g->fillScreen(col(0, 0, 0));
  centerText(g, "Clock'n'Trol", 36, 2, col(80, 220, 235));
  snprintf(line, sizeof line, "Flash %u MB", (unsigned)flashMB);
  centerText(g, line, 72, 2, flashMB >= 16 ? col(120, 230, 120) : col(255, 190, 60));
  if (psramMB > 0) snprintf(line, sizeof line, "PSRAM %u MB", (unsigned)psramMB);
  else             snprintf(line, sizeof line, "PSRAM aus");
  centerText(g, line, 98, 2, psramMB >= 8 ? col(120, 230, 120) : col(255, 190, 60));
  if (tpFound) snprintf(line, sizeof line, "Touch 0x%02X", tpChip);
  else         snprintf(line, sizeof line, "Touch fehlt");
  centerText(g, line, 124, 2, tpFound ? col(120, 230, 120) : col(255, 90, 90));
  snprintf(line, sizeof line, "Fuellen %u ms", (unsigned)(fillUs / 1000));
  centerText(g, line, 150, 2, col(200, 200, 210));
  centerText(g, "Display beruehren", 196, 1, col(180, 190, 200));
}

void report() {
  size_t flashMB = ESP.getFlashChipSize() / (1024 * 1024);
  size_t psramMB = ESP.getPsramSize() / (1024 * 1024);
  Serial.printf("\nClock'n'Trol Hardware-Test\n");
  Serial.printf("Chip: %s, %d Kerne, %d MHz\n", ESP.getChipModel(), ESP.getChipCores(), (int)ESP.getCpuFreqMHz());
  Serial.printf("Flash: %u MB   PSRAM: %u MB   Fuellen: %u ms\n", (unsigned)flashMB, (unsigned)psramMB, (unsigned)(fillUs / 1000));
  if (tpFound) Serial.printf("Touch: gefunden, Chip-ID 0x%02X\n", tpChip);
  else         Serial.println("Touch: NICHT gefunden (SDA/SCL/RST pruefen)");
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);

  // Alle CS-Leitungen sofort auf HIGH. Ein schwebender CS-Pin lässt ein Display bei fremden Daten mithören.
  for (int i = 0; i < LCD_COUNT; i++) { pinMode(LCD_CS[i], OUTPUT); digitalWrite(LCD_CS[i], HIGH); }

  // Gemeinsamer Reset für alle Displays, genau einmal. Die Treiber bekommen
  // keinen Reset-Pin, sonst würde jedes begin() die schon fertigen Displays löschen.
  pinMode(PIN_LCD_RST, OUTPUT);
  digitalWrite(PIN_LCD_RST, HIGH); delay(50);
  digitalWrite(PIN_LCD_RST, LOW);  delay(50);
  digitalWrite(PIN_LCD_RST, HIGH); delay(150);

  // Reihenfolge wie im CS-Scan: erst die äußeren Displays, die Mitte zuletzt
  const int initOrder[LCD_COUNT] = { 0, 1, 3, 4, 2 };
  for (int k = 0; k < LCD_COUNT; k++) {
    int i = initOrder[k];
    Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_LCD_DC, LCD_CS[i], PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED, FSPI);
    lcd[i] = new Arduino_GC9A01(bus, GFX_NOT_DEFINED, 0 /* Drehung */, true /* IPS */);
    if (!lcd[i]->begin(LCD_SPI_HZ)) Serial.printf("Display %d: begin() fehlgeschlagen\n", i + 1);
  }

  // Farbtest: richtige Reihenfolge ist Rot, Grün, Blau, Weiß; jedes Display um eine Farbe versetzt
  const uint16_t cols[4] = { col(255, 0, 0), col(0, 255, 0), col(0, 0, 255), col(255, 255, 255) };
  for (int c = 0; c < 4; c++) {
    for (int i = 0; i < LCD_COUNT; i++) {
      uint32_t t0 = micros();
      lcd[i]->fillScreen(cols[(i + c) % 4]);
      if (i == 0) fillUs = micros() - t0;
    }
    delay(500);
  }

  tpInit();

  // Position von links nach rechts anzeigen
  const uint16_t pc[LCD_COUNT] = { col(255, 200, 60), col(120, 230, 120), col(80, 220, 235), col(255, 140, 200), col(180, 160, 255) };
  for (int i = 0; i < LCD_COUNT; i++) bigDigit(i, '1' + i, pc[i]);
  delay(4000);

  drawCenterStatus();
  for (int i = 0; i < LCD_COUNT; i++) if (i != LCD_CENTER) lcd[i]->fillScreen(col(0, 0, 0));
  report();
  startMs = millis();
}

void loop() {
  // Vier äußere Displays: Sekundenzähler mit 4 Ziffern, nur geänderte Ziffern neu zeichnen
  uint32_t secs = (millis() - startMs) / 1000;
  int d[4] = { (int)(secs / 1000 % 10), (int)(secs / 100 % 10), (int)(secs / 10 % 10), (int)(secs % 10) };
  const int outer[4] = { 0, 1, 3, 4 };
  const uint16_t dc[4] = { col(255, 200, 60), col(120, 230, 120), col(255, 140, 200), col(180, 160, 255) };
  for (int k = 0; k < 4; k++) {
    if (d[k] != lastDigits[k]) { bigDigit(outer[k], '0' + d[k], dc[k]); lastDigits[k] = d[k]; }
  }

  // Mitte: Touch
  int x, y;
  if (tpTouch(x, y)) {
    if (x != lastX || y != lastY) {
      Arduino_GFX *g = lcd[LCD_CENTER];
      if (lastX >= 0) g->fillCircle(lastX, lastY, 9, col(0, 0, 0));
      g->fillCircle(x, y, 8, col(255, 80, 80));
      g->fillRect(60, 166, 120, 22, col(0, 0, 0));
      char s[24]; snprintf(s, sizeof s, "x%d y%d", x, y);
      centerText(g, s, 168, 2, col(255, 255, 255));
      Serial.printf("Touch x=%d y=%d\n", x, y);
      lastX = x; lastY = y;
    }
  }
  if (millis() - lastReport > 5000) { lastReport = millis(); report(); }
  delay(15);
}
