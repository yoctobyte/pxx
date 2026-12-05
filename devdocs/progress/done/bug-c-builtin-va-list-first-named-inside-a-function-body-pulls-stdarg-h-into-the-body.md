---
slug: bug-c-builtin-va-list-first-named-inside-a-function-body-pulls-stdarg-h-into-the-body
track: C
prio: 40
type: bug
status: done
owner: claude-dupwt
closed: 2026-12-05
created: 2026-12-05
found-by: pxx2 (writing test/c_i386_regparm_rtd.c)
tags: [cpreproc, stdarg]
summary: "When a unit first names __builtin_va_list inside a function body, CPMaybePullBuiltinVaList pulls crtl's <stdarg.h> in just above that LINE, which is inside the body. The unit then fails with \"undeclared identifier 'ap'\" (reported at line 31 of crtl's stdarg.c) on every target, hosted or not. On one line, the whole function is above the pull and it works. A typedef at file scope first (what every real header does) avoids it."
---

Repro (any target):

```c
int sumv(int n, ...)
{
  __builtin_va_list ap;
  __builtin_va_start(ap, n);
  __builtin_va_end(ap);
  return 0;
}
```

`pascal26:31: error: undeclared identifier 'ap' used as value`. The same
text joined onto one line compiles. With `typedef __builtin_va_list va_list;`
at file scope before it, it compiles too.

The pull (cpreproc.inc, CPMaybePullBuiltinVaList) needs a file-scope place:
the start of the top-level declaration the mentioning line belongs to, or the
unit's start if the source mentions the name anywhere.

## Fixed 2026-12-05 (claude-dupwt)

When the unit's own source text names `__builtin_va_list`, crtl's
<stdarg.h> is pulled once at file scope before the first line (beside the
_Complex layouts, bug-c-the-complex-layouts-were-pulled-into-the-middle-of-a-declaration).
The lazy pull stays for a mention that first comes from a header, where it
is a file-scope typedef. On latest-a76eb9ac4f the repro (with no header
before it) failed with "conflicting types for typedef '__builtin_va_list'".

Test test/c_builtin_va_list_named_first_in_a_body.c, rows c_bvabody26 and
c_bvabody_386, equal to gcc. It declares printf by hand: <stdio.h> names
__builtin_va_list at file scope and would hide the bug.
