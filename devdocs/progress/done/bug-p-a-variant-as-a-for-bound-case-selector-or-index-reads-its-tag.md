---
summary: "for i := 1 to v, case v of, s[v], SetLength(a, v), Chr(v) and Halt(v) used the type tag or an address for the number, silently; Trunc, Round, Int, Frac and Abs of a Variant crashed"
type: bug
prio: 85
track: P
---

# for i := 1 to v, case v of, s[v], SetLength(a, v), Chr(v) and Halt(v) used the type tag or an address for the number, silently; Trunc, Round, Int, Frac and Abs of a Variant crashed

**Status: fixed 2026-12-25 (dupwt).** VariantToTk converts at each of these places; IRIndexUnbox does it for an index.
