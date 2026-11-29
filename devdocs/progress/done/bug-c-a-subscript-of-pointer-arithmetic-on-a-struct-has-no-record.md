---
slug: bug-c-a-subscript-of-pointer-arithmetic-on-a-struct-has-no-record
track: cfront
prio: 80
type: bug
status: done
owner: pxx2
created: 2026-11-29
closed: 2026-11-29
found-by: pxx2 (while reducing systemd's typesafe_qsort for umbrella-pxx-compiles-systemd)
tags: [cfront, sizeof, struct, silent-miscompile]
summary: "`(p + n)[i]` over a struct pointer had no record: ResolveNodeRec's AN_INDEX arm had no case for a pointer-arithmetic base, so it answered REC_NONE. sizeof((p + 0)[0]) was 8 for every struct, a member read past offset 0 read the wrong bytes, and typeof gave the wrong type. All silent, no diagnostic. systemd's typesafe_qsort(p + i, ...) sorted with element size 8. The binop already carries its pointee record in ASTSOffset (CNodePtrElemRec reads it); the arm now does too. Test c_spa26 against gcc."
---

# A subscript of pointer arithmetic on a struct has no record

Found while reducing systemd's typesafe_qsort (sort-util.h), which is
`qsort((p), (n), sizeof((p)[0]), ...)`. Called with `p + 1` and a 4-byte
struct, the pxx binary sorted `9 3 1 2 0` into `0 0 2 ...`: the element size
was 8.

`*(p + 1)` was right: the AN_DEREF arm and CNodePtrElemRec both read the
binop's ASTSOffset. `(p + n)[i]` goes through ResolveNodeRec's AN_INDEX arm,
which handled an identifier, a field, an index, a deref, a call, an address,
a compound literal and a cast as its base, but not a binop. It answered
REC_NONE, so:

- sizeof answered RecSize(REC_NONE), which is 8, for any struct;
- `(pb + 1)[0].c` and `.s` read the wrong offsets (the old compiler printed
  `4  4 4` where gcc prints `4 y 5 6`);
- `typeof((p + 0)[0])` named the wrong record.

The fix is one arm in compiler/symtab.inc, limited to a pointer-typed binop.
The test covers 4-, 12- and 24-byte structs (`p + n`, `n + p`, `p - n`),
members at offsets 0, 4, 6, 8 and 16, an array member, the address stride,
typeof copies and pointers, a store through it, and the typesafe_qsort
macro.
