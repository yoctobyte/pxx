---
slug: bug-c-pointer-difference-of-dereferenced-calls-is-in-bytes
track: C
prio: 4
type: bug
blocked-by: []
created: 2026-12-09
owner: claude-pxx2
summary: "`*f() - *g()` with f, g returning T** gave the byte distance (and `*f() + 1` stepped one byte): IRPointerStride had no arm for a dereferenced call. libstdc++'s iterator difference reaches the C as that shape, so every growing std::vector wrote its new element past the new buffer."
status: done
---

# Pointer difference of dereferenced calls is in bytes

libstdc++'s `__normal_iterator` difference is `__lhs.base() - __rhs.base()`,
and `base()` returns `const _Iterator&`. The C++17 frontend emits that as
`(*base(&lhs)) - (*base(&rhs))` with base returning `int **`, which is
correct C. The C frontend's IRPointerStride answered the dereference of a
variable (`*pp`, SymTR depth) and of a cast (`*(T **)e`, alias depth), but
not of a call, so the stride fell to the 1-byte default:

- `end() - begin()` on a vector of 3 ints was 12;
- `_M_realloc_append` constructs the new element at
  `__new_start + __elems`, 4x past where it belongs: the element was lost
  and the write landed in whatever followed (stdout's buffer, here).

The AN_DEREF arm now asks the same question of an AN_CALL / AN_CALL_IND,
from the proc's recorded return pointer depth (ProcRetPtrDepth /
ProcRetPtrBaseTk / ProcRetPtrBaseRec).

Test: c_ptrdiff_of_deref_call (rc 42, as gcc): ints, records, `*f() + 1`,
and a T*** call. The libstdc++ e2e probe `vector` now matches g++.

Not this bug: `(**f()).v` (bug-c-member-of-a-double-dereference-of-a-call-crashes)
still crashes; that is member resolution, not the stride.
