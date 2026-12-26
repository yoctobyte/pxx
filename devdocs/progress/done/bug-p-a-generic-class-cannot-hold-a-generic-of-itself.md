---
summary: "TNode<T> = class Kids: TObjectList<TNode<T>>; end was refused: unknown type, in both modes"
type: bug
prio: 60
track: P
---

# TNode<T> = class Kids: TObjectList<TNode<T>>; end was refused: unknown type, in both modes

**Status: fixed 2026-12-25 (dupwt).** The class is declared ahead of the specialization that takes it, and is named by the name it is built under.
