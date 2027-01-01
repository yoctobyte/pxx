---
slug: bug-c-types-compatible-p-says-long-and-long-long-are-the-same
track: C
prio: 30
type: bug
status: done
created: 2026-12-30
summary: __builtin_types_compatible_p said long and long long are the same
---

# C: __builtin_types_compatible_p said long and long long are the same

Fixed 2027-01-01. The key of a type now comes with its C long rank. Two types
with equal keys differ when both ranks are known and differ; a rank that a
typeof(expression) lost keeps the old answer, 1, so that no __same_type()
check of Linux can start to fail for it. `typeof(p - q)` is the long it is.

Left: function pointers that differ only in a long against a long long
parameter still compare equal. Test: c_types_compatible_p_long_ranks.c.
