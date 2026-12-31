#!/usr/bin/env python3
"""Writes lib/rtl/mimic__pxxuninames.py: the names of all characters, packed.

A name is a row of words. The words stand in one list, the most used first; in
the names a word is its number there, in one to three printable characters (see
enc). `~` is a last word that ends in the character's own number (`..-1F000`).
A line holds the names of consecutive characters: the number of the first, a
colon, and the names with a space between them. Names that follow from the
number (Hangul syllables, CJK ideographs) are left out: unicodedata.py makes them.

    python3 tools/gen_unicode_names.py
"""
import collections
import os
import unicodedata

SYM = "".join(chr(c) for c in range(33, 126) if chr(c) not in "\"'\\:~{}%")   # 86 of them
ONE, TWO = 40, 30                     # leading characters of codes of one, of two and of three
N = len(SYM)


def enc(i):
    if i < ONE:
        return SYM[i]
    i -= ONE
    if i < TWO * N:
        return SYM[ONE + i // N] + SYM[i % N]
    i -= TWO * N
    assert i < (N - ONE - TWO) * N * N
    return SYM[ONE + TWO + i // (N * N)] + SYM[i // N % N] + SYM[i % N]


def main():
    names = {}
    for c in range(0x110000):
        n = unicodedata.name(chr(c), "")
        if n and not n.startswith(("CJK UNIFIED IDEOGRAPH-", "HANGUL SYLLABLE ")):
            words = n.split(" ")
            h = "-%04X" % c
            if words[-1].endswith(h):
                words[-1] = words[-1][:-len(h)] + "-~"
            names[c] = words
    count = collections.Counter(w for ws in names.values() for w in ws)
    order = sorted(count, key=lambda w: (-count[w], w))
    code = {w: enc(i) for i, w in enumerate(order)}
    lines = []
    last = -2
    for c in sorted(names):
        t = "".join(code[w] for w in names[c])
        if c == last + 1:
            lines[-1] += " " + t
        else:
            lines.append("%X:%s" % (c, t))
        last = c
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

    def lit(s):
        return "\n".join('            "' + s[i:i + 100] + '"' for i in range(0, len(s), 100))

    with open(os.path.join(here, "lib/rtl/mimic__pxxuninames.py"), "w") as f:
        f.write('''# SPDX-License-Identifier: 0BSD
"""mimic__pxxuninames -- the character names of Unicode %s, packed.

Written by tools/gen_unicode_names.py, which describes the form; not by hand.
"""

SYM = "%s"
ONE = %d
TWO = %d


def words() -> str:
    return (
%s
    )


def names() -> str:
    return (
%s
    )
''' % (unicodedata.unidata_version, SYM, ONE, TWO, lit(" ".join(order)),
            "\n".join(lit(x)[:-1] + '\\n"' for x in lines)))


main()
