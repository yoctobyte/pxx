---
summary: "exdec.inc multiplied a literal's digits by 1.0, a Single product in fpc: a compiler built by fpc (not yet by itself) read real literals to about 7 digits"
type: bug
prio: 40
track: A
status: done
---
# A compiler built by fpc rounds real literals

`w := sig * 1.0` has an integer and a Single literal as operands, and fpc multiplies them as Single.
Self-built compilers were right, so releases and pins never showed it. It is `w := sig` now.
