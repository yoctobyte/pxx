# --dump-pp output of a C++ unit does not recompile the same

Found 31 Dec while reducing clang SemaDecl.cpp. The --dump-pp text of a
4-line unit (Sema.h then Overload.h) fed back as the source fails
differently from the unit itself:

- it repeats the predefs header's `__pxx_complex_*` structs and the
  injected stdarg block (`__pxx_va_elem`, va_list, the `__pxx_va_*`
  prototypes), which the compile then injects again: "redefinition";
- with those removed by hand it stops at pp.cpp:47109, "no viable
  function for a call to `ErrorOr` (at `second`)", which the unit itself
  does not report.

So preprocessed output cannot stand in for the unit when reducing. Files:
/data/tmp/pxx-sdred/t/pp.log (dump), pp.cpp (edited). Not chased.

## Fixed 2027-01-02

--dump-pp now writes `#pragma pxx_preprocessed` as its first line. A source
that starts with it is taken as already preprocessed in one respect: the
stdarg and complex blocks pxx pulls in above their first use
(CPBuiltinVaDone, CPComplexDone) are not pulled a second time. Before, the
dump said "redefinition of `__pxx_complex_float`". The pragma itself is
ignored like any unknown one. Warnings still go to stdout and mix into the
dump; filter `^pascal26:` lines (the test does).
Test: the cx17_dump_pp_recompiles block in test-core (dump, recompile, run).

The second half did not come back: the same Sema.h + Overload.h unit
(/data/tmp/pxx-sdred/t/t10.cpp, SemaDecl.cpp flags) compiles (rc 0), and
its 384k-line dump, fed back unedited, compiles too (rc 0). The ErrorOr
error came from the hand-edited copy, most likely an overload set cut by
the edit.
