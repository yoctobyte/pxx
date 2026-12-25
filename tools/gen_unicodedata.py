#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""Write the tables of lib/rtl/mimic_unicodedata.py from the running python3.

    tools/gen_unicodedata.py >> lib/rtl/mimic_unicodedata.py   (replace the old ones)

A run is its length in base 36 (lower case) and the value's index as an upper
case letter, a `.` before it for 26 more and a `:` for the next 26.
"""
import sys
import unicodedata as u

D = "0123456789abcdefghijklmnopqrstuvwxyz"


def b36(n):
    s = ""
    while True:
        s = D[n % 36] + s
        n //= 36
        if n == 0:
            return s


def runs(f):
    out = []
    names = []
    prev, start = f(0), 0
    for cp in range(1, 0x110001):
        v = f(cp) if cp < 0x110000 else None
        if v != prev:
            if prev not in names:
                names.append(prev)
            i = names.index(prev)
            out.append(b36(cp - start) + ["", ".", ":"][i // 26] + chr(65 + i % 26))
            prev, start = v, cp
    assert len(names) <= 78, names
    return names, "".join(out)


def put(name, text):
    print(name + " = (")
    for i in range(0, len(text), 88):
        print('    "' + text[i:i + 88] + '"')
    print(")")


def table(name, f):
    names, text = runs(f)
    print(name + "_NAMES = " + repr(names))
    put(name, text)


print("_VERSION = " + repr(u.unidata_version))
table("_CAT", lambda c: u.category(chr(c)))
table("_BIDI", lambda c: u.bidirectional(chr(c)))
table("_WIDTH", lambda c: u.east_asian_width(chr(c)))
table("_COMB", lambda c: u.combining(chr(c)))
table("_MIRROR", lambda c: u.mirrored(chr(c)))

# canonical and compatibility decompositions: `<step> [<tag>]cp cp ..`
tags, out, prev = [], [], 0
for cp in range(0x110000):
    d = "" if 0xAC00 <= cp < 0xD7A4 else u.decomposition(chr(cp))
    if d:
        parts, t = d.split(), ""
        if parts[0][0] == "<":
            if parts[0] not in tags:
                tags.append(parts[0])
            t = chr(65 + tags.index(parts.pop(0)))
        out.append(b36(cp - prev) + " " + t + " ".join(b36(int(p, 16)) for p in parts))
        prev = cp
print("_TAGS = " + repr(tags))
put("_DECOMP", ";".join(out))

# the composition exclusions: pairs that decompose but do not compose
ex = [cp for cp in range(0x110000) if not (0xAC00 <= cp < 0xD7A4)
      and len(u.decomposition(chr(cp)).split()) == 2 and u.decomposition(chr(cp))[0] != "<"
      and u.normalize("NFC", chr(cp)) != chr(cp)]
put("_EXCLUDED", " ".join(b36(c) for c in ex))

# numeric values: runs of digits 0..9 first, then the others
dec = [cp for cp in range(0x110000) if u.decimal(chr(cp), -1) == 0]
assert all(u.decimal(chr(c + i)) == i for c in dec for i in range(10))
assert sum(u.decimal(chr(c), -1) >= 0 for c in range(0x110000)) == 10 * len(dec)
put("_ZEROS", " ".join(b36(c) for c in dec))
dig = [c for c in range(0x110000) if u.digit(chr(c), -1) >= 0 and u.decimal(chr(c), -1) < 0]
put("_DIGITS", " ".join(b36(c) + "=" + str(u.digit(chr(c))) for c in dig))
from fractions import Fraction
num, last = [], None
for c in range(0x110000):
    ch = chr(c)
    if u.numeric(ch, None) is None or u.digit(ch, -1) >= 0:
        continue
    f = Fraction(u.numeric(ch)).limit_denominator(1000)
    assert float(f) == u.numeric(ch), (c, f)
    num.append(b36(c) + "=" + str(f))
put("_NUMBERS", " ".join(num))
