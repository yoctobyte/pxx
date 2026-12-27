---
summary: "TNode = record Kids: TArray<TNode> end was refused"
type: bug
prio: 45
track: P
---

# TNode = record Kids: TArray<TNode> end was refused

**Status: fixed 2026-12-27 (dupwt).** TArray<X> inside the record X is read as `array of X`, plain and generic records.
