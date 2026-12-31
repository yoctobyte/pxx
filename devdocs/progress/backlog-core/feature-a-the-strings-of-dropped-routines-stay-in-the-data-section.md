---
slug: feature-a-the-strings-of-dropped-routines-stay-in-the-data-section
title: The strings of dropped routines stay in the data section
track: A
type: feature
prio: 40
status: backlog
owner: unassigned
created: 2026-12-31
found-by: nilpy2
tags: [dce, size, esp32]
blocked-by: []
summary: "Dead-code elimination drops a routine's code but not the string literals that only it names. A program that imports unicodedata and calls only category() carries 440 KB of character names it can not reach."
---

# The strings of dropped routines stay in the data section

`InternStr` (compiler/emit.inc) appends a literal to Data when the parser meets
it. When DCE later drops the routine, the bytes stay.

    import unicodedata
    print(unicodedata.category("a"))

    dce-why:   [match] 12706B  _name_of <- DROPPED
    ok: [code=1007758B  data=683619B ...]

450 KB of those data are the two literals in lib/rtl/mimic__pxxuninames.py, that
only `_name_of` and `_name_find` use, both dropped. `print(1)` has 197 KB of
data; how much of that is dead was not measured.

What it needs: the strings laid out (or compacted) after DCE, with every
reference to a string known: code fixups, static variants, RTTI names. A string
that is named only from dropped bodies goes.
