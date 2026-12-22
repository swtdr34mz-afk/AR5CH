#!/usr/bin/env python3
"""Every parameter and every labelled part has a tooltip line (src/TipsText.h, made from docs/manual-entry.py)."""
import re, sys
tips = set(re.findall(r'\{ "([^"]+)"', open('src/TipsText.h').read()))
def norm(s):
    s = s.upper()
    for ch in '_-/.:': s = s.replace(ch, ' ')
    return re.sub(' +', ' ', ''.join(c for c in s if c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 +>&')).strip()
p, e = open('dsp/Params.cpp').read(), open('src/PluginEditor.cpp').read()
names = re.findall(r'(?:KN|BI|CH|OO)\("[a-z0-9_]+", "([^"]+)"', p) + re.findall(r'\{"[a-z0-9]+", "([^"]+)", -?\d', p)
names += re.findall(r'tipped\("([^"]+)"', e) + re.findall(r'(?:label|tipLabel) = "([^"]+)"', e) + ["VIEW PANEL", "VIEW SOUND", "VIEW SEQ", "LOCK SEQ", "LEGATO", "FINISH", "FOLLOW", "CLEAR", "TIE", "REST", "SHIFT", "EDIT", "SAVE", "PHONE", "PROGRAM", "PARAM", "VALUE", "CLOCK"]
miss = [n for n in names if n != "VIEW " and norm(n) not in tips]
print(len(names), "names, without a line:", miss)
sys.exit(1 if miss else 0)
