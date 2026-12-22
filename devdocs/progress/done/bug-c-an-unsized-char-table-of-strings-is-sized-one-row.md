---
summary: "RESOLVED 2026-12-04: `char a[][4] = {\"ab\", \"c\", \"d\"}` at file scope was sized ONE row (sizeof 4, gcc 12) since 00bf7651fc counted the outer dimension in leaf units and took each string for one leaf. mksh's operator table opname[][4] lost every row but the first, so `$((6 * 7))` failed with \"unexpected '*'\" (nodisx on-site smoke test, reported by a Nodisx session). Under an integer element type a string literal now fills one innermost row; pointer tables keep one leaf per string."
type: bug
track: C
prio: 85
status: done
created: 2026-12-04
found-by: A Nodisx session (nodisx mksh onsite.sh)
tags: [c-frontend, initialisers, regression]
blocked-by: []
---
Regression from 00bf7651fc (2026-11-29), found by bisect between 55100f9964
(good) and 4d085d6d80. CBraceOuterDimCountAt now takes strFillsRow (element
type ordinal, not pointer, not record): a tkString value aligns the cursor to
the next innermost row and fills it. Row c_uctab (x86-64 and i386) checks
sizes and contents against gcc for string rows, designated rows, concatenated
strings, a 3-D table and a pointer table, plus the mksh tokenizer loop.
