---
summary: "TList.Sort was a heap sort, so items that compare equal came out in another order than under fpc and Delphi"
type: bug
prio: 40
track: P
---

# TList.Sort was a heap sort, so items that compare equal came out in another order than under fpc and Delphi

**Status: fixed 2026-12-25 (dupwt).** A quicksort around the middle item. TStringList keeps its stable merge sort: fpc takes a random pivot there.
