---
summary: "With `uses a, b` and a procedure Q in both, the statement `Q;` and `p := @Q` took a's; `P(1)` did too when a uses b itself"
type: bug
prio: 75
track: P
status: done
---
# A call without arguments runs the first unit's routine

Pascal: the unit later in the uses clause has the name. Three ways around it, all silent:

- `Q;` as a statement and `@P` ask FindProc, which answered the first routine registered.
- A call with arguments ranks the units (ProcScopeRank), but by the order they were COMPILED. In
  `uses a, b, c` with a using c, c is compiled before b, so b had the name.

FindProc and FindProcParenless now prefer the nearer unit in Pascal source (ProcOfNearerUnit);
within one unit the first declared stays the representative, and Nil Python keeps its order.
ProcScopeRank ranks by the uses clause.

Tests: `test_last_unit_in_uses_has_the_name`, `test_last_unit_in_uses_has_the_name_2`.
