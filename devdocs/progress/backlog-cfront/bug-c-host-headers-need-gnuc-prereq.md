---
title: "C: a host header crtl does not ship (complex.h -> bits/floatn.h) needs __GNUC_PREREQ / __glibc_clang_prereq"
status: open
area: cfront
created: 2026-12-22
---

`#include <complex.h>` (any C file) fails:

    C #if: expected ':' in conditional expression ... #if (defined __x86_64__
    ? __GNUC_PREREQ (4, 3) : (defined __GNU__ ? ...)) || (__glibc_clang_prereq (3, 9) && ...)

crtl ships no complex.h, so the host's is read, and its bits/floatn.h uses
glibc's compiler-version macros. crtl's features.h is deliberately empty
(it must not claim glibc), so neither macro is defined and `0 (4, 3)` is a
syntax error. Same on the pinned compiler.

Options (owner/crtl decision): define the two compiler-identity macros
(not libc facts) in crtl's sys/cdefs.h, consistent with __GNUC__ = 2
(so __GNUC_PREREQ (4, 3) is 0); or ship a crtl complex.h. Found with
feature-c-complex-conversions.
