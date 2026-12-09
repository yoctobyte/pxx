---
slug: bug-cpp17-placement-new
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: placement new crashed in class templates (gcc alloc-pool.h, libstdc++ vector) and never constructed at the given address
status: done
---

# Placement new

CxsNew walked new's placement field as a CtList, but the parser stores a
cnkCall node there: in a template instance the cloned node id read the list
table out of range (node 1 of an unrelated header; vector.tcc's `__mid`).
It now walks the call's arguments. CxgNewExpr ignored the placement and
called _Znwm; `new (ptr) T` with one pointer argument now constructs at ptr.
Other placement forms keep the allocating path.

Row: cpp17/placement_new_templates.
