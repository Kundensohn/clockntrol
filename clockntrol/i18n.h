// ============================================================
//  i18n.h - Sprache der Uhr (Deutsch oder Englisch)
//  gLang wird beim Start aus /lang.txt gelesen. Texte auf den Displays
//  nutzen LT("deutsch","english"); die Weboberfläche wird im Browser
//  übersetzt (Skript /i18n.js, erzeugt von tools/i18n/build.py).
// ============================================================
#pragma once
#include <Arduino.h>
#include <LittleFS.h>

#define LANG_FILE "/lang.txt"
static uint8_t gLang = 0;                              // 0 = Deutsch, 1 = Englisch
#define LT(de, en) (gLang == 1 ? (en) : (de))

inline void langLoad() {
  gLang = 0;
  File f = LittleFS.open(LANG_FILE, "r");
  if (f) { String s = f.readStringUntil('\n'); s.trim(); if (s == "en") gLang = 1; f.close(); }
}
inline bool langSave(uint8_t l) {
  File f = LittleFS.open(LANG_FILE, "w");
  if (!f) return false;
  f.print(l == 1 ? "en\n" : "de\n"); f.close();
  gLang = l == 1 ? 1 : 0;
  return true;
}
