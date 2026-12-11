---
slug: bug-c-a-deref-of-a-conditional-of-addresses-loses-the-pointee-type
title: "(*(c ? &a.p : &b.p))->f reads every field at offset 0"
track: C
prio: 90
type: bug
status: done
created: 2026-12-11
found-by: pxx (cc1plus finish_function cp/decl.cc:19254, current_binding_level)
owner: pxx2
blocked-by: []
summary: "FIXED 2026-12-11. The deref of a conditional whose arms are addresses of pointer members asked the conditional for its element record, and for `&a.p` that is the record OF a.p, not the one a.p points to, so `->depth` read offset 0. CNodePtrElemRec's AN_DEREF arm now looks through a conditional whose THEN arm is an address, as it already did for `*&x`; CNodePointeeTk takes a pointer conditional's pointee from its THEN arm. Test test/c_deref_conditional_of_addresses.c (rc 42, gcc too). Still open: subscripting it, `(*(c ? &a.p : &b.p))[0].f`, segfaults (another path; gcc's macros do not use it), and `(*(q+1))[1].f` on a 2-D struct array reads `.x` (see bug-c-a-parenthesized-row-of-a-2d-struct-array-uses-the-slot-stride)."
---
