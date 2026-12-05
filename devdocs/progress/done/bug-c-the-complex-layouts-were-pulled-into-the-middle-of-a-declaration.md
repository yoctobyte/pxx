---
title: "C: the _Complex layouts were pulled into the middle of a declaration"
status: done
owner: claude-dupwt
prio: 50
area: cfront
created: 2026-12-05
closed: 2026-12-05
found-by: claude-dupwt (MicroPython v1.24.1 unix port replayed through pxx: 184 of 216 compiles failed)
---

cfront represents `_Complex T` as a struct of two T, declared in crtl's
pxx/complex_types.h. The preprocessor pulled that header in lazily, at the
first expanded line that mentioned `_Complex` or `__complex`, and the
include landed exactly there, which could be inside a declaration:

- a `double _Complex z;` struct MEMBER put the three layout structs inside
  the user's struct: `sizeof` 80 under pxx, 24 under gcc, silently;
- the test was a substring match, so an identifier that only CONTAINS
  `__complex` triggered it too. MicroPython's generated qstr enum has
  `MP_QSTR___complex__`; the header landed inside the enum, and every unit
  that includes py/qstr.h (184 of 216) failed with "stray token at top level".

The header is now pulled once at file scope, before the translation unit's
first line (and after any -include files); the lazy pull is gone. Three
struct declarations per C compile, no code.

Test test/c_complex_layouts_stay_at_file_scope.c, row c_cplxscope26, equal
to gcc (both shapes).

With this fix the MicroPython unix port replay compiles 214 of 216; the two
left are the open owner decisions decide-what-gcc-version-pxx-claims
(nlrx64.c) and decide-crtl-special-math-functions-erf-tgamma-lgamma-and-their-licence
(modmath.c).
