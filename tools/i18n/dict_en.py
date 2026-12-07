# Wörterbuch Deutsch -> Englisch für die Weboberfläche (Schlüssel = deutscher Text, auch mit HTML-Auszeichnung).
# Fehlt ein Eintrag, bleibt der deutsche Text stehen. Neue Texte: hier ergänzen, dann `python3 tools/i18n/build.py`.
import os, re

DICT = {
  # Navigation
  "Übersicht": "Overview", "Geräte": "Devices", "Design": "Design", "Alarme": "Alarms", "Einstellungen": "Settings",
  "← Übersicht": "← Overview", "← Einstellungen": "← Settings",
  # Übersicht
  "Zustand der Uhr und der Verbindung zu Home Assistant.": "Status of the clock and its connection to Home Assistant.",
  "Uhr": "Clock", "Netzwerk": "Network", "Adresse": "Address", "Läuft seit": "Uptime", "Freier Speicher": "Free memory",
  "Gefunden": "Found", "Auf der Uhr": "On the clock", "Geräte auswählen": "Choose devices", "Version": "Version",
  "Home Assistant ist noch nicht verbunden.": "Home Assistant is not connected yet.", "Verbindung einrichten": "Set up connection",
  "Nach neuer Version suchen": "Check for new version",
  "Die Prüfung fragt GitHub über deinen Browser. Neue Versionen spielst du mit dem Web-Flasher per USB-Kabel auf; deine Einstellungen bleiben dabei erhalten.":
    "The check asks GitHub through your browser. Install new versions with the web flasher over a USB cable; your settings are kept.",
  "Suche …": "Checking …", "Web-Flasher öffnen": "Open web flasher",
  "(USB-Kabel nötig). Lade vorher unter Einstellungen eine Sicherung herunter.": "(USB cable needed). Download a backup under Settings first.",
  "Die Prüfung hat nicht geklappt. Ist dein Gerät mit dem Internet verbunden?": "The check failed. Is your device connected to the internet?",
  # Geräte
  "Wähle, welche Räume und Geräte auf der Uhr erscheinen.": "Choose which rooms and devices appear on the clock.",
  "Startraum": "Start room", "Dieser Raum öffnet sich beim Antippen der Uhr zuerst": "This room opens first when you tap the clock",
  "Startraum speichern": "Save start room", "Räume neu laden": "Reload rooms", "Lade … (bis zu 20 Sekunden)": "Loading … (up to 20 seconds)",
  "Nach Änderungen in Home Assistant (neue Geräte, Räume, Sensoren). Deine Auswahl bleibt erhalten. Das Laden dauert bis zu 20 Sekunden.":
    "Use this after changes in Home Assistant (new devices, rooms, sensors). Your selection is kept. Loading takes up to 20 seconds.",
  "Räume und Geräte auf der Uhr": "Rooms and devices on the clock",
  "Häkchen bei allem, was auf der Uhr erscheinen soll; ein Häkchen bei Raum oder Gerät wählt alles darunter. Ziehe ⠿, um die Reihenfolge beim Durchwischen zu ändern. Räume ohne Häkchen erscheinen nicht.":
    "Tick everything that should appear on the clock; ticking a room or device selects everything below it. Drag ⠿ to change the order when swiping. Rooms without a tick do not appear.",
  "Suchen …": "Search …", "Räume und Geräte suchen": "Search rooms and devices",
  "Geräte einklappen": "Collapse devices", "Alles einklappen": "Collapse all",
  "Auswahl und Reihenfolge speichern": "Save selection and order", "Ohne Gerät": "No device", "Ohne Raum": "No room",
  "Ziehen zum Sortieren": "Drag to reorder", "Ziehen zum Sortieren (Tastatur: Alt + Pfeil hoch oder runter)": "Drag to reorder (keyboard: Alt + arrow up or down)",
  "Die gespeicherte Liste ist veraltet (ohne Geräte und Sensoren). Klicke links auf „Räume neu laden“.":
    "The saved list is outdated (without devices and sensors). Click “Reload rooms” on the left.",
  "Räume und Geräte sind noch nicht geladen.": "Rooms and devices are not loaded yet.",
  # Alarme
  "So richtest du Popups für Klingel, Fenster, Wassermelder und Kameras ein.": "Set up popups for doorbells, windows, water sensors and cameras.",
  "Ändert sich in Home Assistant ein Auslöser, den du hier wählst, übernimmt ein Popup alle fünf Displays: außen läutet eine Glocke, in der Mitte stehen Titel und Restzeit. Optional zeigt die Mitte ein Kamerabild und einen Knopf, der in Home Assistant etwas auslöst. Ein Text-Helfer als Auslöser zeigt seinen Text als Titel, so lassen sich viele Meldungen in einem Alarm sammeln. <a href=\"/alert/help\">Ausführliche Anleitung</a>":
    "When a trigger you choose here changes in Home Assistant, a popup takes over all five displays: a bell rings on the outside, and the centre shows the title and remaining time. Optionally the centre shows a camera image and a button that triggers something in Home Assistant. A text helper as trigger shows its text as the title, so many messages can share one alarm. <a href=\"/alert/help\">Detailed guide</a>",
  "Sicherheit und Haftung": "Safety and liability",
  "Eine Aktion führt in Home Assistant wirklich etwas aus, zum Beispiel die Haustür zu öffnen. Die Weboberfläche hat standardmäßig keinen Passwortschutz (einschalten unter <a href=\"/settings#auth\">Einstellungen</a>): Jeder in deinem Netzwerk, der die Uhr aufrufen oder berühren kann, kann Alarme und Aktionen ändern oder auslösen. Richte Aktionen nur ein, wenn du dir dieses Risikos bewusst bist, und nimm für Türen nur Entitäten, die du dafür freigeben willst. Die Alarmfunktion ist keine Alarmanlage und ersetzt keine Rauch-, Wasser- oder Einbruchmelder. Es gibt keine Gewähr, dass ein Alarm ankommt oder eine Aktion ausgeführt wird; für Schäden, auch durch unbeabsichtigt geöffnete Türen, haftet der Autor im gesetzlich zulässigen Rahmen nicht.":
    "An action really does something in Home Assistant, for example opening the front door. The web interface has no password protection by default (turn it on under <a href=\"/settings#auth\">Settings</a>): anyone on your network who can open the clock's pages or touch the clock can change or trigger alarms and actions. Only set up actions if you are aware of this risk, and for doors only use entities you want to release for this. The alarm function is not an alarm system and does not replace smoke, water or burglar detectors. There is no guarantee that an alarm arrives or an action is carried out; to the extent permitted by law, the author is not liable for damage, including from doors opened unintentionally.",
  "Auslöser": "Trigger", "Aus (kein Alarm)": "Off (no alarm)", "aktiv": "on", "aus": "off", "frei": "free",
  "Oder eigene Entität (ersetzt die Auswahl, zum Beispiel ein Sensor)": "Or your own entity (replaces the selection, for example a sensor)",
  "Auslösen bei Zustand": "Trigger on state", "Popup bleibt (Sekunden)": "Popup stays (seconds)", "Titel im Popup": "Popup title",
  "Kamera (zeigt ihr Bild auf der Mitte der Uhr)": "Camera (shows its image on the centre of the clock)", "Keine": "None",
  "Aktion des Knopfs": "Button action", "Beschriftung des Knopfs": "Button label", "Popup testen": "Test popup",
  "Knopf gedrückt halten (sonst genügt ein Tippen)": "Hold the button (otherwise a tap is enough)",
  "Alarme speichern": "Save alarms", "Die Uhr fragt Home Assistant alle 2 Sekunden. Höchstens 5 Alarme.": "The clock asks Home Assistant every 2 seconds. At most 5 alarms.",
  "leer = jede Änderung": "empty = any change", "Leer: jede Änderung außer aus, geschlossen, unbekannt, idle": "Empty: any change except off, closed, unknown, idle",
  "Es klingelt": "Doorbell", "Tür öffnen": "Open door", "Alarm 1": "Alarm 1", "Titel": "Title",
  "Gespeichert.": "Saved.", "Speichern fehlgeschlagen (Flash voll?).": "Saving failed (flash full?).",
  "Entität nicht gültig, nichts gespeichert.": "entity not valid, nothing saved.",
  # Einstellungen
  "Verbindung zu Home Assistant": "Connection to Home Assistant", "Zugriffstoken": "Access token",
  "Speichern und Räume laden": "Save and load rooms", "Langlebiges Zugriffstoken einfügen": "Paste a long-lived access token",
  "gespeichert, leer lassen zum Behalten": "saved, leave empty to keep",
  "Das Token erzeugst du in Home Assistant unter deinem Profil, ganz unten bei „Langlebige Zugriffstoken“.":
    "Create the token in Home Assistant under your profile, at the bottom under “Long-lived access tokens”.",
  "Verbinde … (bis zu 20 Sekunden)": "Connecting … (up to 20 seconds)",
  "WLAN": "Wi-Fi", "Signal": "Signal", "WLAN wechseln": "Change Wi-Fi",
  "WLAN-Daten löschen? Die Uhr startet danach wieder mit dem Hotspot ClocknTrol-Setup.": "Delete Wi-Fi data? The clock will then start with the ClocknTrol-Setup hotspot again.",
  "Passwortschutz": "Password protection", "Neues Passwort (4 bis 32 Zeichen)": "New password (4 to 32 characters)",
  "Passwort setzen": "Set password", "Passwort entfernen": "Remove password", "Passwort": "Password",
  "Das Passwort braucht 4 bis 32 Zeichen.": "The password needs 4 to 32 characters.",
  "Optional. Mit Passwort fragt die Uhr beim Öffnen der Webseiten nach Benutzer <b>admin</b> und dem Passwort. Das schützt vor zufälligem Zugriff im Heimnetz, mehr nicht: Die Seite läuft unverschlüsselt (HTTP). Die Touch-Bedienung an der Uhr bleibt frei. Vergessen? Dann Uhr zurücksetzen oder den Flash komplett löschen.":
    "Optional. With a password, the clock asks for the user <b>admin</b> and the password when you open its pages. This only protects against casual access on your home network: the page is unencrypted (HTTP). Touch control on the clock stays open. Forgotten? Then reset the clock or erase the flash completely.",
  "Benutzername zum Anmelden: <b>admin</b>": "User name for signing in: <b>admin</b>",
  "Sicherung": "Backup",
  "Speichert Home-Assistant-Adresse, Geräteauswahl, Reihenfolge, Startraum, Alarme und Design als Datei auf deinem Gerät. WLAN-Daten und Passwort sind nicht enthalten.":
    "Saves the Home Assistant address, device selection, order, start room, alarms and design as a file on your device. Wi-Fi data and password are not included.",
  "Home-Assistant-Token mitsichern": "Include Home Assistant token",
  "Mit Token lässt sich alles ohne Neueingabe wiederherstellen. Die Datei gibt dann aber Zugriff auf dein Home Assistant: sicher aufbewahren und nicht weitergeben.":
    "With the token, everything can be restored without re-entering it. But then the file grants access to your Home Assistant: keep it safe and do not share it.",
  "Sicherung herunterladen": "Download backup", "Wiederherstellen": "Restore",
  "Sicherung wird geladen …": "Preparing backup …", "Das hat nicht geklappt. Versuche es noch einmal.": "That did not work. Please try again.",
  "Neustart und Zurücksetzen": "Restart and reset", "Neu starten": "Restart", "Auslieferungszustand": "Factory reset",
  "Löscht WLAN-Daten, Home-Assistant-Zugang, Geräteauswahl, Reihenfolge, Startraum, Alarme, Passwort und das gespeicherte Design. Lade vorher eine Sicherung herunter, wenn du die Einrichtung behalten willst. Danach zeigt die Uhr wieder den Hotspot ClocknTrol-Setup.":
    "Deletes Wi-Fi data, Home Assistant access, device selection, order, start room, alarms, password and the saved design. Download a backup first if you want to keep your setup. Afterwards the clock shows the ClocknTrol-Setup hotspot again.",
  "Alles zurücksetzen": "Reset everything",
  "Wirklich alles löschen und die Uhr in den Auslieferungszustand zurücksetzen? Das lässt sich nicht rückgängig machen.":
    "Really delete everything and reset the clock to factory state? This cannot be undone.",
  "Clock'n'Trol Firmware {V} · <a href=\"https://github.com/Kundensohn/clockntrol\" target=\"_blank\" rel=\"noopener\">Quellcode und Anleitungen auf GitHub</a> · Lizenz CC BY-NC-SA 4.0":
    "Clock'n'Trol firmware {V} · <a href=\"https://github.com/Kundensohn/clockntrol\" target=\"_blank\" rel=\"noopener\">Source code and guides on GitHub</a> · License CC BY-NC-SA 4.0",
  # Sicherung wiederherstellen
  "Sicherung wiederherstellen": "Restore backup", "Spielt eine gespeicherte Einrichtung zurück.": "Restores a saved setup.", "Datei wählen": "Choose file",
  "Wähle die Datei, die du vorher unter „Einstellungen“, „Sicherung“ heruntergeladen hast. Geräteauswahl, Reihenfolge, Startraum, Ereignisse und Design auf der Uhr werden dadurch ersetzt. WLAN bleibt, wie es ist. Spiele nur Sicherungen aus eigener Quelle ein.":
    "Choose the file you downloaded earlier under “Settings”, “Backup”. Device selection, order, start room, events and design on the clock will be replaced. Wi-Fi stays as it is. Only restore backups from your own source.",
  "Das ist keine Sicherung dieser Uhr.": "This is not a backup of this clock.",
  "Wird zurückgespielt …": "Restoring …",
  "Gespeichert. Die Uhr lädt jetzt die Räume neu …": "Saved. The clock is now reloading the rooms …",
  "Das hat nicht geklappt. Die Einrichtung auf der Uhr kann jetzt unvollständig sein. Versuche es mit derselben Datei noch einmal.":
    "That did not work. The setup on the clock may now be incomplete. Try again with the same file.",
  # Einrichtung (Hotspot) und Meldungsseiten
  "Willkommen! Wähle dein WLAN aus, damit die Uhr ins Netz kommt.": "Welcome! Choose your Wi-Fi so the clock can join your network.",
  "Mit dem WLAN verbinden": "Connect to Wi-Fi", "Oder Name von Hand eingeben": "Or enter the name manually", "Speichern und verbinden": "Save and connect",
  "Danach startet die Uhr neu und ist in deinem Netz unter <b>http://clockntrol.local</b> erreichbar.":
    "Afterwards the clock restarts and is reachable on your network at <b>http://clockntrol.local</b>.",
  "Netz nicht in der Liste?": "Network not in the list?", "Neu suchen": "Search again",
  "Bitte ein Netzwerk auswählen.": "Please choose a network.", "Zurück": "Back",
  "Klappt die Verbindung nicht, erscheint der Hotspot ClocknTrol-Setup nach etwa 20 Sekunden wieder.":
    "If the connection fails, the ClocknTrol-Setup hotspot reappears after about 20 seconds.",
  "WLAN-Daten gelöscht. Verbinde dich mit dem Hotspot ClocknTrol-Setup.": "Wi-Fi data deleted. Connect to the ClocknTrol-Setup hotspot.",
  "Die Uhr startet neu. Lade die Seite in ein paar Sekunden neu.": "The clock is restarting. Reload the page in a few seconds.", "Neu laden": "Reload",
  "Die Uhr wird zurückgesetzt und startet neu. Das dauert etwa 10 Sekunden. Verbinde dich danach mit dem Hotspot ClocknTrol-Setup.":
    "The clock is being reset and restarts. This takes about 10 seconds. Afterwards connect to the ClocknTrol-Setup hotspot.",
}

# Anleitung (/alert/help): Reihenfolge wie die Blockelemente in ALERT_HELP (web_pages.h), 43 Einträge
HELP_EN = [
 "Here you learn how to set up a popup on the clock for a doorbell, an open window, a water sensor and the like. You only need this web interface and Home Assistant.",
 "What an alarm does",
 "When a trigger you chose changes in Home Assistant, the clock takes over all five displays: a pulsing bell rings on the outside, and the centre shows the title and remaining time. Optionally there is a button that triggers something in Home Assistant, such as opening the door, and always a “Close” button. The clock stores the alarms itself; in Home Assistant you set up nothing except the trigger.",
 "Way 1: A sensor triggers directly (window, water sensor)",
 "Open <a href=\"/alert\">Alarms</a>.",
 "For <b>Alarm 1</b>, choose the <b>Trigger</b> from the list (shown as “Name (entity_id)”).",
 "Enter a <b>Popup title</b>, for example “Office window open”.",
 "Set the duration (5 to 300 seconds) and click <b>Save</b>.",
 "The popup appears when the state changes and is not “off”, “closed”, “unknown” or “idle” afterwards. So a window sensor triggers when it opens, not when it closes. The state right after the clock starts counts as the starting point and triggers nothing. There are 5 alarms; if the trigger is set to “Off (no alarm)”, the alarm is switched off.",
 "The selection lists are grouped by room from Home Assistant; entities without a room are at the bottom under “No room”. If your trigger is missing from the list (for example a regular sensor), enter its entity_id under <b>Or your own entity as trigger</b>, such as <code>sensor.front_door_last_activity</code>. With <b>Trigger on state</b> you set the value at which the popup appears, for example <code>on</code> or <code>open</code>. If left empty, every change triggers, except to “off”, “closed”, “unknown” or “idle”.",
 "Way 2: Collective message with a text helper",
 "With a text helper you need only one alarm for any number of messages. An automation in Home Assistant writes the message into the helper, and the clock shows that text as the title. An empty text means: no alarm.",
 "<b>Step 1: Create the helper in Home Assistant.</b>",
 "<b>Settings</b>, <b>Devices &amp; services</b>, tab <b>Helpers</b>, bottom right <b>Create helper</b>, <b>Text</b>.",
 "Name for example “Alarm clock message” (this becomes <code>input_text.alarm_uhr_meldung</code>), <b>Maximum length</b> 60, <b>Create</b>.",
 "<b>Step 2: Create the alarm on the clock.</b> Under <a href=\"/alert\">Alarms</a>, for a free alarm choose the helper as trigger in the group “Helper text (text becomes title)”. The “Title” field then only applies to “Test popup”; in operation the clock shows the text from the helper. Save.",
 "<b>Step 3: Create the automation in Home Assistant.</b> <b>Settings</b>, <b>Automations &amp; scenes</b>, <b>Create automation</b>, three dots top right, <b>Edit in YAML</b>, replace the content (example: window):",
 "Replace the sensor and the text. For every further case create its own automation with a different text. Important: the text must stay for at least about 5 seconds (the clock polls every 2 seconds). Clearing it at the end is necessary so the next message triggers a popup again, even with the same text. <code>mode: queued</code> shows two alarms in quick succession one after the other.",
 "Way 3: Doorbell with a button to open the door",
 "Choose a free alarm. <b>Trigger:</b> the ring event of your intercom (group “Events”). <b>Title:</b> “Doorbell”.",
 "<b>Button action:</b> the entity that opens the door (button, lock, switch, script or automation). <b>Label:</b> “Open door”.",
 "Leave <b>Hold the button</b> ticked so the door cannot open by accident (without the tick a tap is enough). Save.",
 "<b>Safety:</b> The action really opens something. Test first with a harmless entity (for example a test button). Anyone standing in front of the clock can press the button. The clock's web page has no password protection by default: anyone on your network can change or trigger alarms and actions. Under <b>Settings</b>, Password protection, you can turn on a password (user admin). It keeps casual visitors out, but the page stays unencrypted. Only set up door openers if you are aware of this risk. Also: the clock can open doors, so only firmware from a source you trust belongs on it (your own build or the official repository). Tampered firmware could trigger the door opener without you noticing. This also applies to later update routes over the internet: they are only as safe as the account the files come from. Liability: The alarm function is not an alarm system and does not replace smoke, water or burglar detectors. There is no guarantee that an alarm arrives or an action is carried out; to the extent permitted by law, the author is not liable for damage, including from doors opened unintentionally. With a camera in the alarm, the centre of the clock shows its image (refreshed every few seconds). At the top you zoom with − and +, drag with your finger to move the section, and the X at the bottom closes the alarm. A camera alarm does not expire.",
 "Several alarms at once",
 "If a second alarm triggers while one is running, it waits in a queue (up to four). The right side display then shows the title of the next alarm instead of the bell, and how many more follow. As soon as the running alarm ends, the next one moves up.",
 "Test",
 "After saving, every alarm with a trigger gets the button <b>Test popup</b>. It starts the popup immediately. For a real test, trigger the sensor or, in Home Assistant under <b>Developer tools</b>, <b>Actions</b>, run the action <code>input_text.set_value</code> with your helper and the value “Test”.",
 "If something does not work",
 "Lists on the “Alarms” page are empty",
 "The clock cannot reach Home Assistant. Check the connection under “Settings”, reload the page.",
 "No popup when opening",
 "The clock needs up to 2 seconds. Check that the sensor really changes to “on”. If it was already “on”, it does not trigger again.",
 "Text helper triggers only once",
 "The helper was not cleared in between. Build the clearing into the automation.",
 "Button shows “Failed”",
 "The action could not be carried out in Home Assistant. Check the entity and the permission.",
 "Popup disappears too early",
 "Increase the alarm duration (up to 300 seconds).",
 "Limits",
 "At most 5 alarms.",
 "The title is fixed per alarm, except with a text helper.",
 "The action of an alarm is always the same, with a collective message for all cases.",
 "The clock polls every 2 seconds and can miss very short state changes.",
]

def help_pairs(here):
    s = open(os.path.join(here, '..', '..', 'clockntrol', 'web_pages.h'), encoding='utf-8').read()
    h = s[s.index('ALERT_HELP'):]
    h = h[h.index('R"HTML(') + 7:h.index(')HTML"')]
    items = [m.group(2).strip() for m in re.finditer(r'<(p|li|h2|h3|td|th|dt|dd|a)(?:\s[^>]*)?>(.*?)</\1>', h, re.S)]
    assert len(items) == len(HELP_EN), (len(items), len(HELP_EN))
    return dict(zip(items, HELP_EN))

# Regeln für Texte mit Zahlen: (Regulärer Ausdruck über den ganzen Text, Ersatz mit $1, $2 ...)
RULES = [
  [r"(\d+) Tg\. (\d\d:\d\d:\d\d)", "$1 d $2"],
  [r"(\d+) Etagen, (\d+) Räume, (\d+) Geräte", "$1 floors, $2 rooms, $3 devices"],
  [r"Verbunden\. (\d+) Etagen, (\d+) Räume, (\d+) Geräte\.", "Connected. $1 floors, $2 rooms, $3 devices."],
  [r"(\d+) Geräte ausgewählt", "$1 devices selected"],
  [r"(\d+) Geräte", "$1 devices"],
  [r"Gespeichert: (\d+) Geräte erscheinen auf der Uhr\.", "Saved: $1 devices appear on the clock."],
  [r"Wiederhergestellt: (\d+) Geräte erscheinen auf der Uhr\.", "Restored: $1 devices appear on the clock."],
  [r"Nur (\d+) von (\d+) Geräten wurden gespeichert\.", "Only $1 of $2 devices were saved."],
  [r"Neue Version (.+) verfügbar\.", "New version $1 available."],
  [r"Du hast die neueste Version \((.+)\)\.", "You have the latest version ($1)."],
  [r"Regel (\d+): (.+)", "Rule $1: $2"],
  [r"Sicherung erkannt: (\d+) Dateien, Home Assistant: (.+), mit Token\.", "Backup recognised: $1 files, Home Assistant: $2, with token."],
  [r"Sicherung erkannt: (\d+) Dateien, Home Assistant: (.+), ohne Token \(ein vorhandenes Token bleibt\)\.", "Backup recognised: $1 files, Home Assistant: $2, without token (an existing token is kept)."],
  [r"Sicherung erkannt: (\d+) Dateien(.*)", "Backup recognised: $1 files$2"],
  [r"Wird zurückgespielt … (\d+) %", "Restoring … $1 %"],
  [r"Gespeichert als (.+) \((\d+) KB\)\.", "Saved as $1 ($2 KB)."],
  [r"Die Jetzige Einrichtung auf der Uhr wird ersetzt(.*)\. Fortfahren\?", "The current setup on the clock will be replaced$1. Continue?"],
  [r"Die jetzige Einrichtung auf der Uhr wird ersetzt und die Home-Assistant-Adresse auf (.+) gesetzt\. Fortfahren\?", "The current setup on the clock will be replaced and the Home Assistant address set to $1. Continue?"],
  [r"Die jetzige Einrichtung auf der Uhr wird ersetzt\. Fortfahren\?", "The current setup on the clock will be replaced. Continue?"],
  [r"Gespeichert\. Die Uhr verbindet sich jetzt mit „(.+)“.*", "Saved. The clock is now connecting to “$1”."],
]

# Designer (/design) und virtuelle Uhr: statische Texte und Meldungen
DICT.update({
  "12 Stunden (01:05)": "12 hours (01:05)", "24 Stunden (13:05)": "24 hours (13:05)", "7-Segment Bubble": "7-segment bubble",
  "Design-Name": "Design name", "Virtuelle Uhr": "Virtual clock", "Alle 12": "All 12", "Alles auf einem Display": "Everything on one display",
  "An": "On", "An (07:29)": "On (07:29)", "Analog": "Analog", "Anordnung": "Layout", "Arabisch (1, 2, 3)": "Arabic (1, 2, 3)", "Art": "Type",
  "Auf Nixie-Standard zurücksetzen": "Reset to Nixie default", "Auf die Uhr speichern": "Save to clock", "Aufdruck (matt)": "Print (matte)",
  "Aus": "Off", "Aus (7:29)": "Off (7:29)", "Außenring": "Outer ring", "Balken": "Bars", "Bei 3 Uhr": "At 3 o'clock", "Bei 6 Uhr": "At 6 o'clock",
  "Bei LCD und Game Boy hat das Menü das Papier und die Schrift der Ziffern. Die Menüfarbe gilt dann nicht.": "With LCD and Game Boy the menu uses the paper and ink of the digits. The menu colour does not apply then.",
  "Bei der Ziffern-Uhr zeigen die fünf Displays die Zeit. Die Belegung gibt es bei „Alles auf einem Display“ und bei Analog.": "With the digit clock all five displays show the time. The assignment is available under “Everything on one display” and Analog.",
  "Bei „Kompakt“ und „Analog“ bleiben vier Röhren frei für Entitäten.": "With “Compact” and “Analog”, four tubes stay free for entities.",
  "Bild entfernen": "Remove image", "Bild-Deckkraft": "Image opacity", "Burroughs": "Burroughs", "CRT (Zeilen + RGB)": "CRT (lines + RGB)", "Chronograph": "Chronograph",
  "Darstellung": "Appearance", "Dash": "Dash", "Datumsfenster": "Date window", "Design als Datei sichern": "Save design as file", "Design aus Datei laden": "Load design from file",
  "Design von der Uhr entfernen": "Remove design from clock",
  "Die Menüfarbe färbt Text, Ringe und Punkte ein. Zum Ansehen tippst du in der Vorschau oben auf den Doppelpunkt.": "The menu colour tints text, rings and dots. To see it, tap the colon in the preview above.",
  "Digital": "Digital", "Digital kompakt (1 Display)": "Digital compact (1 display)", "Displays": "Displays", "Doppelpunkt": "Colon", "Drei Nebenzifferblätter": "Three sub-dials", "Dünn": "Thin",
  "Ein Display zeigt die Uhr. Die anderen zeigen eine Entität, das Wetter, die Einkaufsliste, den Müll oder bleiben aus.": "One display shows the clock. The others show an entity, the weather, the shopping list, the waste collection, or stay off.",
  "Eine Vorlage setzt alle Regler des Zifferblatts. Danach kannst du jeden einzeln ändern.": "A preset sets all dial controls. Afterwards you can change each one individually.",
  "Eine Vorlage setzt alle Regler. Danach kannst du jeden einzeln ändern.": "A preset sets all controls. Afterwards you can change each one individually.",
  "Eine Zeile (12:34)": "One line (12:34)", "Extra fett": "Extra bold", "Farbe und Glühen": "Colour and glow", "Farbe und Pulsieren": "Colour and pulsing", "Fett": "Bold",
  "Filter im Menü": "Filter in menu", "Filter, Wölbung, Kratzer": "Filter, curvature, scratches", "Flipdot": "Flip-dot", "Form": "Shape", "Format": "Format", "Führende Null": "Leading zero",
  "Game Boy": "Game Boy", "Gefüllt": "Filled", "Glas": "Glass", "Größe": "Size", "Hauchdünn": "Hairline", "Hintergrundbild": "Background image", "Innenglühen": "Inner glow",
  "Jede Röhre atmet in eigenem Takt. Bei 0 ist das Pulsieren aus.": "Each tube breathes at its own pace. At 0 the pulsing is off.",
  "Keine": "None", "Keine Nebenzifferblätter": "No sub-dials", "Keins": "None", "Kernfarbe": "Core colour", "Klappzahl": "Flip digit", "Kratzer": "Scratches", "LCD": "LCD",
  "Leicht": "Light", "Leuchtdraht": "Filament", "Leuchten": "Glow", "Leuchtend": "Luminous", "Leuchtende Linie": "Glowing line", "Leuchtfarbe": "Glow colour", "Leuchtgröße": "Glow size",
  "Leuchtstärke": "Glow strength", "Linienbreite": "Line width", "Linienfarbe": "Line colour", "Linienstärke": "Line weight", "Linse (rund)": "Lens (round)", "Markierungen": "Markers",
  "Mehr": "More", "Menü": "Menu", "Menü-Schrift": "Menu font", "Menüfarbe": "Menu colour", "Menüs auf dem Touch-Display": "Menus on the touch display",
  "Minute: Breite": "Minute: width", "Minute: Länge": "Minute: length", "Minutenmarken": "Minute markers", "Mit Glas und Reflex": "With glass and reflection",
  "Mit einem Foto eines Zifferblatts als Hintergrund lassen sich berühmte Uhren nachbauen. Zeiger, Zahlen und Datum liegen darüber.": "With a photo of a dial as background you can recreate famous watches. Hands, numbers and date sit on top.",
  "Muster": "Pattern", "Neon, Grün": "Neon, green", "Neon, Rosa": "Neon, pink", "Neon Grün": "Neon green", "Nixie Standard": "Nixie default", "Normal": "Normal", "Nur 12 / 3 / 6 / 9": "Only 12 / 3 / 6 / 9",
  "Nur Zeiger (Blätter im Bild)": "Hands only (dial in image)", "Oberfläche": "Surface", "Ohne": "None", "Pulsieren": "Pulsing", "Punkte": "Dots", "Punktmatrix": "Dot matrix", "Raster": "Grid",
  "Rauschen": "Noise", "Reflexionsstärke": "Reflection strength", "Rote Scheibe": "Red disc", "Röhre": "Tube", "Römisch (I, II, III)": "Roman (I, II, III)", "Scheibe": "Disc", "Schrift": "Font",
  "Schriftgröße": "Font size", "Schwert": "Sword", "Sekunden: Farbe": "Seconds: colour", "Sekunden: Scheibe": "Seconds: disc", "Sekundenzeiger": "Seconds hand", "Siebensegment Grün": "Seven-segment green",
  "Siebensegment Rot": "Seven-segment red", "Siebensegment": "Seven-segment", "7-Segment Grün": "7-segment green", "Stil": "Style", "Strich": "Stroke", "Striche": "Strokes", "Strichstärke": "Stroke weight",
  "Stunde: Breite": "Hour: width", "Stunde: Länge": "Hour: length", "Stundenformat": "Hour format", "Stärke": "Strength", "Tempo": "Speed", "Terminal": "Terminal",
  "Tipp auf den Doppelpunkt öffnet das Menü": "Tapping the colon opens the menu", "Touch-Display": "Touch display", "Tron, Eisblau": "Tron, ice blue", "Typ und Vorlage": "Type and preset",
  "Uhr": "Clock", "Uhrentyp": "Clock type", "VFD": "VFD", "Vier Röhren, je eine Ziffer": "Four tubes, one digit each", "Vorlage": "Preset", "Waben": "Honeycomb",
  "Was die fünf Displays zeigen": "What the five displays show", "Was wo angezeigt wird": "What is shown where", "Wölbung (verzerrt)": "Curvature (distorted)", "Zahlen": "Numbers",
  "Zahlenart": "Number style", "Zahlengröße": "Number size", "Zahlenschrift": "Number font", "Zeiger": "Hands", "Zeigerform": "Hand shape", "Zeilen": "Lines", "Zeit": "Time", "Zellgröße": "Cell size",
  "Zifferblatt": "Watch face", "Zifferblatt mit Zeigern": "Watch face with hands", "Zifferblattfarbe": "Dial colour", "Ziffern": "Digits", "Ziffern dahinter": "Digits behind",
  "Ziffern oder Zifferblatt": "Digits or watch face", "Ziffernhöhe": "Digit height", "Zu große Werte werden begrenzt, damit alles ins runde Display passt.": "Values that are too large are limited so everything fits the round display.",
  "Zusätze": "Extras", "Zwei Zeilen (12 / 34)": "Two lines (12 / 34)", "Zylinder senkrecht": "Cylinder vertical", "Zylinder waagerecht": "Cylinder horizontal",
  "Bahnhofsuhr": "Railway clock", "Eleganz": "Elegance", "Entdeckeruhr": "Explorer watch", "Leuchtziffern": "Luminous digits", "Mondchronograph": "Moon chronograph", "Taucheruhr": "Diver's watch",
  "VFD Türkis": "VFD turquoise", "Pixel": "Pixel", "Einkaufsliste": "Shopping list", "Müllkalender": "Waste calendar", "Wetter-Entität": "Weather entity", "Entität wählen": "Choose entity",
  "links außen": "far left", "Mitte": "Centre", "rechts außen": "far right", "Eigenes Bild": "Custom image",
  "Datei nicht lesbar": "File not readable", "Lade hoch …": "Uploading …", "Räume alte Dateien auf …": "Cleaning up old files …",
  "Eigenes Design von der Uhr entfernt, es gelten wieder die eingebauten Nixie-Bilder.": "Custom design removed from the clock; the built-in Nixie images apply again.",
  "Gespeichert. Die Uhr zeigt jetzt dieses Design.": "Saved. The clock now shows this design.",
  "Keine Uhr erreichbar (läuft die Seite nicht auf der Uhr?). Mit „Als Datei sichern“ geht nichts verloren.": "No clock reachable (is the page not running on the clock?). Nothing is lost with “Save as file”.",
})

DICT.update({
  "Ereignisse, bei denen die Uhr ein Popup zeigt.": "Events for which the clock shows a popup.",
  "Verbindung, Sicherheit und Wartung der Uhr.": "Connection, security and maintenance of the clock.",
  "Anleitung: Alarme einrichten": "Guide: setting up alarms",
  "Ereignisse": "Events", "Binärsensoren": "Binary sensors", "Helfer-Schalter": "Helper switches", "Helfer-Text (Text wird Titel)": "Helper text (text becomes title)",
  "Kameras": "Cameras", "Tasten": "Buttons", "Helfer-Tasten": "Helper buttons", "Schlösser": "Locks", "Abdeckungen": "Covers", "Personen": "People",
  "Schalter": "Switches", "Skripte": "Scripts", "Szenen": "Scenes", "Automationen": "Automations",
})
DICT.update({"sensor.beispiel": "sensor.example", "homeassistant.local:8123": "homeassistant.local:8123"})
