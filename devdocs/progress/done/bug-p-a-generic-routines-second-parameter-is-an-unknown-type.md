---
summary: "TDictionary<K, V> in Group<K, V> was unknown type K"
type: bug
prio: 70
track: P
---

# TDictionary<K, V> in Group<K, V> was unknown type K

**Status: fixed 2026-12-25 (dupwt).** Only the parameters of generic types were collected; T worked because the
library uses that name.
