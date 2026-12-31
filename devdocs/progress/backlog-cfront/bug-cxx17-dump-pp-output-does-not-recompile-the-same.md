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
