---
slug: bug-c-inttypes-before-stdlib-loses-null
title: "<inttypes.h> before <stdlib.h> left NULL undefined"
track: C
prio: 80
type: bug
status: done
created: 2026-12-12
found-by: claude-pxx2
owner: claude-pxx2
blocked-by: []
summary: "FIXED 2026-12-12. Including <inttypes.h> auto-pulls crtl's impl, and the pull defines a temporary NULL (bug-c-a-program-defined-null-hides-null-from-a-pulled-crtl-impl). The impl's own <stddef.h> then set crtl's guard and skipped its `#ifndef NULL` body; the temporary NULL was undefined after the pull, so the program's later <stddef.h>/<stdlib.h> was a no-op and NULL was gone: \"undeclared identifier 'NULL'\" in 106 of cmake 3.31.9's 546 C units (KWIML's int.h includes <inttypes.h> first). CPAutoPullCrtlImpl now keeps the temporary NULL when the pull is what first set PXX_CRTL_STDDEF_H, and still drops it when the guard was already set (the GRUB case). Test test/c_inttypes_then_stdlib_keeps_null.c, beside c_program_defined_null_before_crtl.c."
---
