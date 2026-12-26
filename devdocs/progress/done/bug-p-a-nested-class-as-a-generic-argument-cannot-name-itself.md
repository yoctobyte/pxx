---
summary: "TNodes = specialize TObjectList<TNode> with TNode nested, holding a TNodes of its own, was refused"
type: bug
prio: 65
track: P
---

# TNodes = specialize TObjectList<TNode> with TNode nested, holding a TNodes of its own, was refused

**Status: fixed 2026-12-25 (dupwt).** EmitHoistedDecls lifts the nested types ahead of the specialization: X = class; for every class first, then the specializations that name them, then the classes. The lifted class still belongs to its outer class.
