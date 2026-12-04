---
slug: bug-c-typeof-of-a-pointer-to-pointer-loses-its-depth
track: C
prio: 55
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail
tags: [cfront, generic, typeof]
summary: "typeof of a pointer two or more levels deep (`typeof(l)` with `char **l`, `typeof(call())` returning `char **`) declared a pointer to an unknown pointer, so _Generic found no `char **:`; `typeof(*(call()))` lost its pointee entirely. systemd's STRV_FOREACH over strv_skip() hit it."
---

The typeof(expr) arm in ParseCDeclType now records a depth >= 2
pointer's depth, base kind and base record in tdPtrDepth/tdPtrBaseTk/
tdElemRec, the slots a `T **` typedef fills, so the block after the
specifiers gives the declaration its full shape. A call (and `*call` /
`call[i]`, one level less) takes the proc's return shape
(ProcRetPtrDepth/BaseTk/BaseRec); other nodes take CNodePtrDepth and
CNodePtrBaseTk, with the record from the bottom of the _Generic
descriptor chain. When `*call` leaves one level, its pointee is the base
kind. The shared CNodePtr* helpers were not given a call arm on purpose:
they feed codegen everywhere.

Row c_genmem26 (gcc-identical), shared by both tickets.
