// ============================================================
//  Clock'n'Trol – Display-Diagnose (5x GC9A01), ESP32-S3 N16R8
//
//  Gleiche Verkabelung wie clockntrol_hwtest, gleiche Arduino-IDE-Einstellungen.
//    MOSI/DIN 11   SCLK/CLK 12   DC 9   RST 8   BL 18 (nur Mitte, Rest an 3V3)
//    CS von links nach rechts: 17, 16, 10, 15, 14
//
//  Der Sketch läuft in Schleife und zeigt zwei Dinge:
//
//  TEIL 1  EINZELTEST (langsam, 10 MHz)
//    Alle Displays werden schwarz, dann leuchtet jedes Display nacheinander
//    1 Sekunde lang weiß: von links nach rechts, immer nur eines.
//    -> Leuchten zwei Displays gleichzeitig?  CS-Leitung kurzgeschlossen oder
//       nicht angeschlossen (ein Display ohne CS hört bei allen mit).
//    -> Bleibt ein Display immer dunkel?  Dessen CS, Strom oder Daten prüfen.
//
//  TEIL 2  TAKT-LEITER (4, 10, 20, 27, 40 MHz)
//    Pro Stufe: Farbwechsel Rot, Grün, Blau, Weiß auf allen Displays, danach
//    4 Sekunden ein Testbild: oben die Taktstufe, Mitte die Position (1 bis 5),
//    darunter die CS-Nummer und acht Farbbalken. Das Bild wird dabei ständig
//    neu gesendet, sporadische Fehler fallen also auf.
//    -> Ab welcher Stufe wird welches Display fehlerhaft?  Das merkst du dir.
//       Fehler erst bei 27 oder 40 MHz = Leitungen zu lang/Kontakte zu schlecht,
//       mit 20 MHz läuft die Uhr trotzdem flüssig.
// ============================================================
#include <Arduino_GFX_Library.h>

#define PIN_SCK      12
#define PIN_MOSI     11
#define PIN_LCD_DC    9
#define PIN_LCD_RST   8
#define PIN_LCD_BL   18

#define LCD_COUNT     5
static const int8_t LCD_CS[LCD_COUNT] = { 17, 16, 10, 15, 14 };   // links nach rechts

static const uint32_t SPEEDS[] = { 4000000, 10000000, 20000000, 27000000, 40000000 };
#define SPEED_COUNT (sizeof(SPEEDS) / sizeof(SPEEDS[0]))

Arduino_GFX *lcd[LCD_COUNT];

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

const uint16_t BLACK = 0x0000;
const uint16_t POSCOL[LCD_COUNT] = { rgb(255, 200, 60), rgb(120, 230, 120), rgb(80, 220, 235), rgb(255, 140, 200), rgb(180, 160, 255) };
const uint16_t BARS[8] = { rgb(255, 0, 0), rgb(255, 128, 0), rgb(255, 255, 0), rgb(0, 255, 0),
                           rgb(0, 255, 255), rgb(0, 0, 255), rgb(255, 0, 255), rgb(255, 255, 255) };

// Neue Bus-/Display-Objekte pro Taktstufe: die Bibliothek merkt sich den Takt
// nur beim ersten begin() einer Instanz. Der Reset-Pin bleibt aus den Treibern
// draußen (wird einmal in setup() gepulst), sonst würden fertige Displays gelöscht.
void buildAll(uint32_t speed) {
  for (int i = 0; i < LCD_COUNT; i++) {
    Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_LCD_DC, LCD_CS[i], PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED, FSPI);
    lcd[i] = new Arduino_GC9A01(bus, GFX_NOT_DEFINED, 0, true);
    lcd[i]->begin(speed);
  }
}

void fillAll(uint16_t c) {
  for (int i = 0; i < LCD_COUNT; i++) lcd[i]->fillScreen(c);
}

void centerText(Arduino_GFX *g, const char *s, int y, uint8_t size, uint16_t fg) {
  int16_t x1, y1; uint16_t w, h;
  g->setTextSize(size);
  g->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  g->setTextColor(fg, BLACK);                 // deckender Hintergrund: Neuzeichnen flackert nicht
  g->setCursor((240 - (int)w) / 2, y);
  g->print(s);
}

void drawPattern(int i, uint32_t speed, bool clear) {
  Arduino_GFX *g = lcd[i];
  if (clear) g->fillScreen(BLACK);
  char s[16];
  snprintf(s, sizeof s, "%u MHz", (unsigned)(speed / 1000000));
  centerText(g, s, 34, 3, rgb(200, 200, 210));
  char d[2] = { (char)('1' + i), 0 };
  centerText(g, d, 70, 8, POSCOL[i]);
  snprintf(s, sizeof s, "CS %d", LCD_CS[i]);
  centerText(g, s, 140, 2, rgb(200, 200, 210));
  for (int b = 0; b < 8; b++) g->fillRect(40 + b * 20, 170, 20, 36, BARS[b]);
}

// Teil 1
void singleTest() {
  buildAll(10000000);
  fillAll(BLACK);
  delay(600);
  for (int i = 0; i < LCD_COUNT; i++) {
    lcd[i]->fillScreen(rgb(255, 255, 255));
    delay(1000);
    lcd[i]->fillScreen(BLACK);
    delay(200);
  }
}

// Teil 2
void speedLadder() {
  for (unsigned s = 0; s < SPEED_COUNT; s++) {
    uint32_t speed = SPEEDS[s];
    buildAll(speed);
    const uint16_t cols[4] = { rgb(255, 0, 0), rgb(0, 255, 0), rgb(0, 0, 255), rgb(255, 255, 255) };
    for (int c = 0; c < 4; c++) { fillAll(cols[c]); delay(400); }
    for (int i = 0; i < LCD_COUNT; i++) drawPattern(i, speed, true);
    uint32_t t0 = millis();
    while (millis() - t0 < 4000) {
      for (int i = 0; i < LCD_COUNT; i++) drawPattern(i, speed, false);
    }
  }
}

void setup() {
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);

  // Alle CS-Leitungen sofort auf HIGH, damit kein Display an einem schwebenden CS mithört
  for (int i = 0; i < LCD_COUNT; i++) { pinMode(LCD_CS[i], OUTPUT); digitalWrite(LCD_CS[i], HIGH); }

  pinMode(PIN_LCD_RST, OUTPUT);
  digitalWrite(PIN_LCD_RST, HIGH); delay(50);
  digitalWrite(PIN_LCD_RST, LOW);  delay(50);
  digitalWrite(PIN_LCD_RST, HIGH); delay(150);
}

void loop() {
  singleTest();
  speedLadder();
}
