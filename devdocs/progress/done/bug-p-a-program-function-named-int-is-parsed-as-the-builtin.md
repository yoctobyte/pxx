---
slug: bug-p-a-program-function-named-int-is-parsed-as-the-builtin
track: P
prio: 40
type: bug
blocked-by: []
created: 2026-12-08
owner: frank-user
found-by: "pxx, writing test/cpp17/cxx_constexpr.pas (2026-12-08); fpc 3.2.2 is the oracle"
summary: "A program's own `function Int(a, b: Integer): Integer` does not shadow the system Int: pxx parses `Int(4, 2)` as the one-argument builtin and fails with \"expected ')' before ','\". fpc 3.2.2 calls the program's function and prints 42."
status: done
---

# A program's function named Int is parsed as the builtin

    program shadow_int;
    function Int(a, b: Integer): Integer;
    begin
      Int := a * 10 + b;
    end;
    begin
      WriteLn(Int(4, 2));
    end.

- **fpc 3.2.2:** prints `42`.
- **pxx:** refuses it with `pascal26:7: error: expected ')' before ','`, `near: begin WriteLn ( Int ( 4 >>> , 2 )`.

A declaration in the program's scope must hide a System unit routine of the
same name, as it does for other names. It is likely that the other builtins
the parser special-cases by name are affected too (Trunc, Round, Frac, Abs,
...). The fix should check the symbol table before taking the builtin path,
and the test should cover several such names.

Workaround in use: test/cpp17/cxx_constexpr.pas names its helper `IntLit`.

## Done 2026-12-23

All 101 builtin routine names were tried as a program's own function or
procedure with 0, 1 and 2 parameters (303 programs, fpc 3.2.2 as the oracle).
Wrong before: Int, Trunc, Round, Frac, SizeOf, BitSizeOf, Eof, Val and Default;
Trunc, Round, SizeOf and BitSizeOf with one parameter silently called the
builtin. `OwnRoutineHidesIntrinsic` (symtab.inc) now asks whether the unit
being compiled, or the enclosing class, declares the name. A used unit's
routine does not count: textfile declares Eof(f) and the C units round/trunc.

`System.Round(x)` and the other three float builtins were refused when the
program had its own; the qualifier is now read before the builtin is chosen.

Test: test/test_a_programs_own_routine_hides_the_builtin.pas (output of fpc).
Left: a routine named Default,
bug-p-a-routine-named-default-is-refused.
