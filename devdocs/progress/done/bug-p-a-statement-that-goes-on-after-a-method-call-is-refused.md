---
summary: "`Add.Assign(x);` inside a method was refused"
type: bug
prio: 50
track: P
---

# `Add.Assign(x);` inside a method was refused

**Status: fixed 2026-12-24 (dupwt).** Only a free function at the head of a statement could be followed by a selector; both arms share ParseCallChainStatement now. Test: test/test_a_statement_goes_on_after_a_method_call.pas.
