---
title: "C: __builtin_types_compatible_p(typeof(<pointer>), T *) answers 0"
status: done
owner: claude-pxx
prio: 70
area: cfront
---

```c
struct pd { int x; }; struct pp { struct pd *pd; } p, *pp = &p;
__builtin_types_compatible_p(typeof(pp->pd), struct pd *)   /* gcc 1, pxx 0 */
```

Every typeof of a pointer, and every pointer typedef (`typedef struct pd *PD`),
compared unequal to the same type written with a star. ParseCDeclType reports a
pointer two ways: written stars leave depth and base in CTypePtrDepth /
CTypePtrBase*; a one-level pointer that arrives whole (typeof, typedef) has
depth 0 and its pointee in CTypeElemTk/Rec. CParseOneTypeKey keyed the raw
fields, so the two spellings never matched.

Found by the Rainyday GPU census (rerun10): i915's px_used()/px_pt() pick
their arm with `__builtin_choose_expr` over two such tests, took the `(void)0`
arm and stopped with IR_UNSUPPORTED (gen8_ppgtt.c, intel_ppgtt.c).

## Done 2026-12-03

CParseOneTypeKey builds one canonical key per type: (base kind, base record
only for a record, depth, `v` for plain void, `c` for a const pointee, function
signature), then the written stars and array suffix. Top-level qualifiers are
dropped (`struct pd *const` matches `struct pd *`, as gcc); a pointee's const
counts (`const struct pd *` does not match `struct pd *`). typeof of a pointer
expression now carries its pointee's const (from CExprCG). Test
c_types_compatible_p_on_typeof_of_a_pointer (rows c_tcptr26, c_tcptr26_i386),
16 comparisons plus the i915 shape, against gcc. gen8_ppgtt and intel_ppgtt
now compile.
