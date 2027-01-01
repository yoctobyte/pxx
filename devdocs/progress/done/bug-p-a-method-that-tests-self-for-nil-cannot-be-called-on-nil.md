---
summary: "`function T.N: Integer; begin if Self = nil then ...` called on nil stopped with runtime error 216: the emitted nil check came first"
type: bug
prio: 50
track: P
status: done
---
# A method that tests Self for nil cannot be called on nil

feature-a-emitted-nil-checks assumed that the check changes no working program. It does: a
non-virtual method may be called on nil, and testing Self is how Pascal code handles that.

While lexing, RecordNilSelfMethods notes each method whose body has `Self = nil`, `Self <> nil`,
the reverse, or `Assigned(Self)`; calls to those get no check. All others keep it, also a method
that never uses Self, where fpc would run it. `{$NILCHECKS OFF}` and `--no-nil-check` as before.

Test: `test_method_that_tests_self_for_nil`.
