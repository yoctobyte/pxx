---
slug: bug-c-generic-on-an-array-member-of-structs-matches-nothing
track: C
prio: 55
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail
tags: [cfront, generic, typeof]
summary: "_Generic over an array member whose elements are structs (systemd's `PartitionPolicy policies[]`, through const_generic in bsearch_safe) matched no association; and a member of a const object (`const P *pp; pp->x`, `&pp->n`) lost the const, so const_generic picked `void *`."
---

CExprPtrCG gave up on an array member of records; it now decays to a
pointer to the member's record (RecFieldRecId). CFieldBaseIsConstObj says
whether the object a member is read from is const: a pointer operand's
pointee const (`p->m` is AN_FIELD over AN_DEREF), a named object's
declaration, or an outer member's answer. The array-member arm and the
AN_ADDR arm (`&cp->n`) apply it.

Not covered: `&(const T){..}` (a compound literal's const) still reads as
non-const, and `*p` with an UNSIZED `char (*p)[]` parameter (systemd
basic/tmpfile-util.c) still matches nothing.

Row c_genmem26 (gcc-identical), shared by both tickets.
