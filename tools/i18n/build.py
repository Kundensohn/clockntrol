#!/usr/bin/env python3
"""Erzeugt clockntrol/i18n_js.h (gzip-komprimiertes Übersetzungsskript) aus i18n.js.tpl und dict_en.py.
Aufruf: python3 tools/i18n/build.py   (im Repo-Hauptordner)"""
import gzip, json, os, sys
here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, here)
from dict_en import DICT, RULES, help_pairs
DICT = dict(DICT); DICT.update(help_pairs(here))
_ino = open(os.path.join(here, '..', '..', 'clockntrol', 'clockntrol.ino'), encoding='utf-8').read()
_v = __import__('re').search(r'#define FW_VERSION "([^"]+)"', _ino).group(1)
DICT = {k.replace('{V}', _v): v.replace('{V}', _v) for k, v in DICT.items()}      # Versionsnummer im Fußtext
tpl = open(os.path.join(here, 'i18n.js.tpl'), encoding='utf-8').read()
js = tpl.replace('/*DICT*/{}', json.dumps(DICT, ensure_ascii=False, separators=(',', ':')))
js = js.replace('/*RULES*/[]', json.dumps(RULES, ensure_ascii=False, separators=(',', ':')))
b = gzip.compress(js.encode('utf-8'), 9, mtime=0)
lines = [','.join(str(x) for x in b[i:i + 60]) for i in range(0, len(b), 60)]
out = ('// Erzeugt von tools/i18n/build.py: Übersetzungsskript für die Weboberfläche (gzip)\n#pragma once\n#include <Arduino.h>\n'
       'static const size_t I18N_GZ_LEN = %d;\nstatic const uint8_t I18N_GZ[] PROGMEM = {\n' % len(b)) + ',\n'.join(lines) + '\n};\n'
target = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, '..', '..', 'clockntrol', 'i18n_js.h')
open(target, 'w', encoding='utf-8').write(out)
print('Einträge:', len(DICT), 'Regeln:', len(RULES), 'Skript', len(js), 'Byte, gzip', len(b), '->', os.path.abspath(target))
