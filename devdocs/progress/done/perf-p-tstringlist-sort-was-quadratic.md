---
summary: "TStringList.Sort was an insertion sort and CompareText copied both strings"
type: bug
prio: 50
track: P
---

# TStringList.Sort was an insertion sort and CompareText copied both strings

**Status: fixed 2026-12-24 (dupwt).** A stable merge sort that moves plain words, and comparisons in place: 200,000 lines take 0.2 s (fpc 0.34 s). CompareText folds to upper case and AnsiCompareText to lower, as in fpc, so the underscore sorts where fpc puts it. Test: test/test_compare_text_folds_like_fpc.pas.
