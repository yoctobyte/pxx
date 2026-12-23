---
prio: 70
track: P
status: done
summary: "FIXED 2026-12-23. A nested routine with a parameter or local named like an enclosing variable, calling a sibling that captures that variable, passed its OWN one: silently the wrong variable read and written when the types agree, `no overload of Emit$65 matches` when they do not."
---

```pascal
function Outer(p: Integer): Integer;
var k: Integer;
  procedure Emit(x: Integer); begin k := x * 10; end;
  function Sib(x: Integer): Integer;
  var k: Integer;
  begin k := x; Emit(x + 1); Sib := k; end;     { fpc 5, pxx 60 }
```

Found when the compiler itself did this (cvector.inc: `Several` has a `k`,
`Emit` used the outer `k` as scratch) and an argument node turned up as a value.
The published compiler and pin v456 have it.

**Cause.** Captures are hidden arguments, spelled by name at each call site and
resolved in that scope (`ParseNestedRoutine`). The same hole existed for
`Result` when a nested function calls a procedure that captures it, and was
noted in the code as known.

**Fix.** Where a routine around the call declares the name itself (or is a
function and the name is Result), `NestShadowedActuals` spells the argument
`k$up<tag>`. The free-variable scan captures that from the enclosing `k`, so it
threads down like any other capture, at any depth. A routine's call of itself
now passes its own parameters on by their own names.

`PXXDBG=p.shadow` lists the calls where this applies.

Test: test/test_a_nested_routine_that_shadows_a_captured_variable.pas, output
the same as fpc 3.2.2.
