// ============================================================
//  backup.h – Sicherung und Wiederherstellen der Einrichtung.
//
//  Die Sicherung ist eine JSON-Datei, die der Browser speichert:
//    {"clockback":1,"fw":"...","prefs":{"haurl":..,"startarea":..,"hatoken":..},
//     "files":{"/ha_sel.txt":"..","/ha_order.txt":"..","/alert.txt":"..","/design/theme.txt":".."}}
//  Nicht enthalten: WLAN-Daten und der Zwischenspeicher der Räume
//  (der wird nach dem Wiederherstellen neu von Home Assistant geholt).
//  Das Token ist nur dabei, wenn es ausdrücklich angefordert wird.
// ============================================================
#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <Preferences.h>
#include "ha_client.h"
#include "nav.h"
#include "widgets.h"

// Nur diese Dateien dürfen gesichert und zurückgespielt werden.
inline bool bkPathOk(const String& p) {
  if (p == HA_SELECT_FILE || p == HA_ORDER_FILE || p == AL_FILE) return true;
  if (!p.startsWith("/design/") || !p.endsWith(".txt")) return false;
  String n = p.substring(8, p.length() - 4);               // wie designName(): [a-z0-9_], höchstens 12 Zeichen
  if (n.length() == 0 || n.length() > 12) return false;
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
  }
  return true;
}

// Nur diese Einstellungen dürfen zurückgespielt werden.
inline bool bkPrefOk(const String& k) { return k == "haurl" || k == "hatoken" || k == "startarea"; }

// Ein Zeichen als Inhalt eines JSON-Textes anhängen (ohne Anführungszeichen drumherum)
inline void bkAppendEsc(String& o, char c) {
  switch (c) {
    case '"':  o += "\\\""; break;
    case '\\': o += "\\\\"; break;
    case '\n': o += "\\n"; break;
    case '\r': o += "\\r"; break;
    case '\t': o += "\\t"; break;
    default:
      if ((uint8_t)c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", (unsigned)(uint8_t)c); o += b; }
      else o += c;
  }
}
inline String bkEsc(const String& s) {
  String o; o.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) bkAppendEsc(o, s[i]);
  return o;
}

// Eine Datei als  "pfad":"inhalt"  an den Browser schicken
inline void bkSendFile(WebServer& srv, const String& path, bool& first) {
  if (!bkPathOk(path)) return;
  File f = LittleFS.open(path, "r");
  if (!f) return;
  if (f.isDirectory()) { f.close(); return; }
  srv.sendContent(String(first ? "" : ",") + "\"" + path + "\":\"");
  first = false;
  uint8_t buf[512];
  String o; o.reserve(1100);
  while (f.available()) {
    int n = f.read(buf, sizeof buf);
    if (n <= 0) break;
    o = "";
    for (int i = 0; i < n; i++) bkAppendEsc(o, (char)buf[i]);
    srv.sendContent(o);
  }
  f.close();
  srv.sendContent("\"");
}

inline void bkSend(WebServer& srv, const char* fw, bool withToken) {
  srv.sendHeader("Cache-Control", "no-store");
  srv.setContentLength(CONTENT_LENGTH_UNKNOWN);
  srv.send(200, "application/json", "");

  Preferences p; p.begin(PREFS_NS, true);
  String o = "{\"clockback\":1,\"fw\":\"" + bkEsc(String(fw)) + "\",\"prefs\":{";
  o += "\"haurl\":\"" + bkEsc(p.getString("haurl", "")) + "\"";
  o += ",\"startarea\":\"" + bkEsc(p.getString("startarea", "")) + "\"";
  if (withToken) o += ",\"hatoken\":\"" + bkEsc(p.getString("hatoken", "")) + "\"";
  p.end();
  o += "},\"files\":{";
  srv.sendContent(o);

  bool first = true;
  bkSendFile(srv, HA_SELECT_FILE, first);
  bkSendFile(srv, HA_ORDER_FILE, first);
  bkSendFile(srv, AL_FILE, first);
  File d = LittleFS.open("/design");
  if (d && d.isDirectory()) {
    for (File e = d.openNextFile(); e; e = d.openNextFile()) {
      String nm = e.name(); int sl = nm.lastIndexOf('/');
      nm = "/design/" + nm.substring(sl + 1);
      e.close();
      bkSendFile(srv, nm, first);
    }
    d.close();
  }
  srv.sendContent("}}");
  srv.sendContent("");
}

// Vor dem Wiederherstellen: alles löschen, was die Sicherung ersetzt
inline void bkClear() {
  LittleFS.remove(HA_SELECT_FILE);
  LittleFS.remove(HA_ORDER_FILE);
  LittleFS.remove(AL_FILE);
  int c;
  do {                                                      // in Runden, falls es mehr als 20 Design-Dateien gibt
    File d = LittleFS.open("/design");
    String names[20]; c = 0;
    if (d && d.isDirectory()) {
      for (File e = d.openNextFile(); e && c < 20; e = d.openNextFile()) {
        String nm = e.name(); int sl = nm.lastIndexOf('/');
        names[c++] = "/design/" + nm.substring(sl + 1);
      }
      d.close();
    }
    for (int i = 0; i < c; i++) LittleFS.remove(names[i]);
  } while (c == 20);
}

// Eine Einstellung zurückspielen. Ein leeres Token behält das bisherige.
inline bool bkSetPref(const String& k, String v) {
  if (!bkPrefOk(k) || v.length() > 1000) return false;
  if (k == "haurl") v = haNormalizeUrl(v);
  if (k == "hatoken" && v.isEmpty()) return true;
  Preferences p; p.begin(PREFS_NS, false);
  p.putString(k.c_str(), v);
  p.end();
  return true;
}

// Ein Stück einer Datei schreiben: part 0 überschreibt, danach wird angehängt
inline bool bkPutFile(const String& path, int part, const String& body) {
  if (!bkPathOk(path)) return false;
  if (path.startsWith("/design/")) LittleFS.mkdir("/design");
  File f = LittleFS.open(path, part == 0 ? "w" : "a");
  if (!f) return false;
  size_t w = f.print(body);
  f.close();
  return w == body.length();
}
