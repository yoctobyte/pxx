---
summary: "const k: K in a method made TDictionary<K, V> in the class an unknown type K"
type: bug
prio: 65
track: P
---

# const k: K in a method made TDictionary<K, V> in the class an unknown type K

**Status: fixed 2026-12-25 (dupwt).** A type parameter whose name the template also declares was substituted only
after `:` and `of`. The argument list of a generic counts too.
