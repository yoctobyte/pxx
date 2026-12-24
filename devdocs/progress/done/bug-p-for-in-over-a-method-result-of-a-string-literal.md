---
summary: "for s in 'a b'.Split([' ']) iterated as a string"
type: bug
prio: 35
track: P
---

# for s in 'a b'.Split([' ']) iterated as a string

**Status: fixed 2026-12-24 (dupwt).** A container that starts with a literal was always taken for text. Test: test/test_for_in_over_a_literal_helper_result.pas.
