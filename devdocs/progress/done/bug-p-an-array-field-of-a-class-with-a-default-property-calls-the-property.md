---
summary: "Owner.List[i] called the element class's default property"
type: bug
prio: 80
track: P
---

# Owner.List[i] called the element class's default property

**Status: fixed 2026-12-25 (dupwt).** Both selector loops looked for a default property on `[` before asking whether
the value is an array of that class. TDictionary<K, TList<V>> did not compile.
