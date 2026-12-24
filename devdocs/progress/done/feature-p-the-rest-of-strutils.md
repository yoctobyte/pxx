---
summary: "About 80 StrUtils functions were missing"
type: bug
prio: 55
track: P
---

# About 80 StrUtils functions were missing

**Status: fixed 2026-12-24 (dupwt).** Searching, soundex, Roman numerals, padding, trimming by set, number bases, command-line splitting. Written from FPC 3.2.2's measured results; test_strutils_search_soundex_roman and test_strutils_edge_cases compare them. Three FPC bugs are not copied: see the interface comment.
