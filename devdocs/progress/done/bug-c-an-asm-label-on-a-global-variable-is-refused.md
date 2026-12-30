---
slug: bug-c-an-asm-label-on-a-global-variable-is-refused
track: C
prio: 60
type: bug
status: done
created: 2026-12-30
summary: "long v asm(\"sym\"); at file scope failed with expected semicolon before asm since 021a131bd5 (not in a pin); __GNUC_PREREQ was undefined after <complex.h> since 72eec12a10."
---

# Two C regressions after pin v457

`021a131bd5` made the semicolon after a declaration mandatory; the file-scope variable parser
used to stop in front of `asm("sym")` and leave the label to `CParseFileScopeAsm`. It does again.

`72eec12a10` gave crtl its own `<complex.h>`. glibc's includes `<sys/cdefs.h>`, so programs
find `__GNUC_PREREQ` after it; crtl's does now too.

Tests: the existing `test/c_asm_label.c` and `test/c_the_host_complex_header_parses.c`.
