// ============================================================
//  hardware.h – alles, was vom Board abhängt, steht NUR hier.
//  Beim Umstieg auf den ESP32-S3 wird nur diese Datei angepasst.
// ============================================================
#pragma once

// ---- Welches Board? (genau eine Zeile aktiv lassen) ----
// #define BOARD_DEV_ESP32        // Entwicklungsboard ESP32 / WROOM-32, Displays virtuell im Browser
#define BOARD_CLOCKNTROL_S3      // fertige Uhr: ESP32-S3 N16R8 mit 5 runden Displays

#if defined(BOARD_DEV_ESP32)
  #define BOARD_NAME        "ESP32 Entwicklungsboard"
  #define PIN_SETUP_BUTTON  0       // BOOT-Taste: 5 s halten = WLAN-Daten löschen
  #define PIN_STATUS_LED    2       // blaue LED auf vielen Devboards (-1 = keine)
  #define DISPLAY_VIRTUAL   1       // Displays werden im Browser angezeigt

#elif defined(BOARD_CLOCKNTROL_S3)
  #define BOARD_NAME        "Clock'n'Trol ESP32-S3"
  #define PIN_SETUP_BUTTON  0
  #define PIN_STATUS_LED    -1
  #define DISPLAY_VIRTUAL   0
  // Pinbelegung für das ESP32-S3-DevKitC (N16R8). Frei bleiben bewusst:
  // GPIO 0/3/45/46 (Strapping), 19/20 (USB), 26-37 (Flash und PSRAM), 43/44 (UART).
  // Alle Displays teilen sich Takt, Daten, DC und Reset; nur CS ist je Display eigen.
  #define PIN_SPI_SCK    12
  #define PIN_SPI_MOSI   11
  #define PIN_LCD_DC      9
  #define PIN_LCD_RST     8
  #define PIN_LCD_BL     18         // Hintergrundlicht des Touch-Displays (die anderen Displays an 3V3)
  // SPI-Takt der Displays. Gemessen am Aufbau mit Steckleisten: bis 20 MHz sauber, bei 27 und 40 MHz
  // Fehler. Ein Vollbild braucht bei 20 MHz rechnerisch etwa 46 ms.
  #define LCD_SPI_HZ      20000000
  #define LCD_COUNT       5
  // Reihenfolge von links nach rechts: Stunden-Zehner, Stunden-Einer, MITTE (Touch), Minuten-Zehner, Minuten-Einer
  #define PIN_LCD_CS     { 17, 16, 10, 15, 14 }
  #define LCD_CENTER      2         // Index des Mitteldisplays in PIN_LCD_CS
  // Touch (CST816, I2C-Adresse 0x15) sitzt am Mitteldisplay
  #define PIN_TOUCH_SDA   4
  #define PIN_TOUCH_SCL   5
  #define PIN_TOUCH_INT   6
  #define PIN_TOUCH_RST   7

#else
  #error "Bitte in hardware.h ein Board auswählen."
#endif
