# Drittkomponenten

Der eigene Quellcode, die Dokumentation und die Gehäuse-Daten dieses Projekts stehen unter CC BY-NC-SA 4.0 (siehe `LICENSE`).
Folgende Teile stammen von Dritten und behalten ihre eigene Lizenz. Sie stecken auch in der fertigen Firmware (`docs/flasher/firmware/`), deshalb steht der erforderliche Hinweis hier.

| Komponente | Verwendung | Lizenz |
|---|---|---|
| GFX Library for Arduino (moononournation) | Display-Treiber GC9A01, Version 1.7.0 | BSD-Lizenz, Copyright (c) 2012 Adafruit Industries (Text unten) |
| JPEGDEC (Larry Bank) | JPEG-Dekodierung für Ziffern und Kamerabilder, Version 1.8.5 | Apache License 2.0, Copyright 2020 BitBank Software, Inc. (Lizenzdatei der Bibliothek geprüft) |
| Roboto, Breite „Condensed“ (The Roboto Project Authors) | als Bitmap-Font in `clockntrol/ui_font.h`, erzeugt aus der Variable-Font-Datei von Google Fonts | SIL Open Font License 1.1, Copyright 2011 The Roboto Project Authors (Text: [licenses/Roboto-OFL-1.1.txt](licenses/Roboto-OFL-1.1.txt)) |
| Arduino-ESP32 Core (Espressif) | Plattform | LGPL-2.1 (Lizenz des Repositorys `espressif/arduino-esp32`, geprüft) |

Die Bibliotheken liegen nicht im Quellcode-Repository; sie werden über den Arduino-Bibliotheksverwalter installiert.
Rechtsverbindlich sind die Lizenzdateien der jeweiligen Projekte.

Vollständiger Lizenztext von JPEGDEC (Apache License 2.0, mit Copyright-Zeile): [licenses/JPEGDEC-Apache-2.0.txt](licenses/JPEGDEC-Apache-2.0.txt).

## GFX Library for Arduino

Software License Agreement (BSD License)

Copyright (c) 2012 Adafruit Industries.  All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

- Redistributions of source code must retain the above copyright notice,
  this list of conditions and the following disclaimer.
- Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.
