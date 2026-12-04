---
slug: bug-c-a-local-function-pointer-array-refuses-designators
track: C
prio: 55
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (shared/condition.c)
tags: [cfront, initializers, function-pointers]
summary: "A block-scope `RET (*name[N])(params) = { [K] = f, .. }` was refused ('expected C expression'): the local function-pointer-array arm read each element with ParseCExpr and had no designator or row-brace support. File scope already worked."
---

# A local function-pointer array refuses designators

ParseCLocalDeclAST's array-of-function-pointers arm now reads the list
into (index, expression) pairs first: `[K] =` moves the position, a
nested `{..}` is one row of a `(*h[R][C])(..)` array, an unsized array is
one past its highest index, and every element the list does not name is
zero-filled (also for `= {}`). The assignments are then emitted by
CFpArrInitAppend. A later designator for the same index is emitted later,
so it wins, as in C.

Row c_lfpdes26 (gcc-identical).
