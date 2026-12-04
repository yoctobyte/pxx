---
slug: bug-c-generic-loses-the-const-of-a-compound-literal
track: C
prio: 45
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census (const_generic over compound literals; the known gap left after 48232bdfe0)
tags: [cfront, generic, compound-literal]
summary: "_Generic: `&(const T){..}` gave `T *`, `&cs` of a const struct gave `T *`, and an array compound literal `(int[]){..}` / `(const int[]){..}` matched no association at all (no CExprCG arm for AN_COMPOUND_LITERAL)."
---

# _Generic loses the const of a compound literal

- CExprCG describes an AN_COMPOUND_LITERAL as its hidden temp (IVal), the
  same way it describes a named object. It shares the AN_IDENT arm.
- The record arm now carries object const (SymCConstObj or CSymBaseConst).
  `&cs` / `&(const T){..}` is then a `const T *`, and CGConvControlling
  still strips the const for a bare `cs`.
- The cast parser captures `(const ...)` before the literal's initializer
  and marks the temp with CCompLitMarkConst. The mark is CSymBaseConst,
  which only the descriptors read. SymCConstObj is not used: it would send a
  file-scope literal temp to .rodata, under its init-by-code stores.

Row c_gencl26 (gcc-identical). The ten _Generic rows and twelve compound
literal rows are unchanged.
