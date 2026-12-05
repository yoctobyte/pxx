---
slug: feature-b-the-codepage-map-units-fpcs-compiler-uses
title: "lib/rtl has none of the codepage map units FPC's compiler uses (cp1251 ...)"
track: B
prio: 55
type: feature
status: done
owner: claude-pxx
found-by: claude-pxx
created: 2026-12-05
tags: [rtl, charset, fpc-corpus]
blocked-by: []
summary: "DONE 2026-12-05. FPC widestr.pas `uses` nineteen codepage map units (cp1251, cp866, cp8859_5, cp1253, cp8859_1, cp850, cp437, cp1252, cp646, cp874, cp856, cp852, cp8859_2, cp1250, cp1254..cp1258); 12 corpus units stopped at `unit source not found: cp1251`. tools/gen_charmaps.py now generates them into lib/rtl from glibc's charmaps, in fpc's unit shape; --check compares every table with fpc's rtl/charmaps entry by entry (all 19 identical, cp856 through five listed Microsoft-variant bytes). The 12 units moved to widestr.pas:229 Utf8ToUnicode."
---

# The codepage map units FPC's compiler uses

## What was missing

widestr.pas `uses` nineteen `cpNNN` units, which fpc ships in
rtl/charmaps and registers with charset at initialization. pxx's
lib/rtl/charset.pas is the registry, but no map unit existed, so 12 corpus
units stopped at `uses: unit source not found: cp1251`.

## Done

`tools/gen_charmaps.py` reads glibc's `/usr/share/i18n/charmaps` and writes
`lib/rtl/cpNNN.pas`: the forward table (byte -> code point, `umf_unused`
for an undefined byte), the reverse table sorted by code point, and the
`tunicodemap` registered at initialization. The data is glibc's; fpc's
files are the oracle only. `--check DIR` compares every table, codepage
number, lastchar and cpname with fpc's and fails on any difference:

- 18 tables are identical as read.
- cp856: glibc ships IBM's variant, fpc Microsoft's (unicode.org
  MICSFT/PC/CP856.TXT). Five bytes differ (0x1A, 0x1C, 0x7F, 0xEE, 0xFA);
  the generator lists them as overrides with that source.
- cp646 registers as codepage 20127 named 'ISO646-US', and the three 8859
  units as '8859-N', as fpc's do; getmap(name) finds them by that string.

Test codepage_maps_register_and_convert (fpc 3.2.2): every map registered,
a checksum of its forward table, its byte round trip, and lookups by name
and number. -O2, i386, aarch64, arm32, riscv32, wasm32 by hand.

Corpus: the 12 units moved to `widestr.pas:229 Utf8ToUnicode` (system
unit in fpc); none regressed; both-ok unchanged at 33.

## Log
- 2026-12-05 — resolved.
