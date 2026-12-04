---
title: "C: a program that defines NULL before crtl's stddef.h leaves a pulled crtl impl with no NULL"
status: done
owner: claude-dupwt
prio: 60
area: cfront
created: 2026-12-04
found-by: pxx2's GRUB host-tools census (32 compiles; GRUB's mm.h defines NULL first)
---

`#define NULL ((void *) 0)` before `#include <string.h>` failed with
"undeclared identifier 'NULL' used as value, in: lib/crtl/src/string.c".

A pulled crtl impl is preprocessed with the program's macros hidden but
crtl's own visible (CPMFromCrtl), header guards included. The program's
NULL made stddef.h skip its `#ifndef NULL` body while still setting
PXX_CRTL_STDDEF_H; inside the impl the guard said "included" and the
program's NULL was hidden, so there was none. `#undef NULL` after stddef.h
did the same.

Not a regression of 4c2ba6d7d6: latest-839585e8a2 and pxx2's own tree
fail identically.

Fix (CPAutoPullCrtlImpl): when NULL is not visible at the start of a pull,
define crtl's `NULL 0` for it and #undef it again while the hide window is
still up, so only that entry is tombstoned and the program's NULL is
untouched (sizeof(NULL) stays the program's).

Other macros a crtl header defines under `#ifndef` would have the same
shape; NULL is the one programs predefine. Generalise if another shows up.

Test: row c_nullpre26 (test/c_program_defined_null_before_crtl.c) vs gcc.
