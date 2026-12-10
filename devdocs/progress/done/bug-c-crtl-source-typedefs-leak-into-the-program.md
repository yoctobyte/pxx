---
slug: bug-c-crtl-source-typedefs-leak-into-the-program
track: C
prio: 30
type: bug
status: done
owner: pxx2
created: 2026-12-10
found-by: pxx2 (GRUB 2.14 host-tools replay, after the int64_t change)
tags: [crtl, cparser, typedef, grub]
summary: "Auto-pulled crtl sources are spliced in at the include point and share one typedef table with the program. A program with its own `typedef struct grub_file FILE` (GRUB posix_wrap/stdio.h) gets crtl's `typedef struct _IO_FILE FILE` from crtl/src/stdio.c, both in crtl's code and in the rest of the program. Tags already split per side (CTagKeyFor); typedefs do not. 30 GRUB x86_64-efi host-tool compiles stop at `no member named 'fmem'` in crtl/src/stdio.c."
---

# crtl source typedefs leak into the program

Reproducer (also fails with the published master compiler 0d087d6b86):

    struct my_file { int x; };
    typedef struct my_file FILE;
    #include <stdlib.h>
    int main (void) { FILE f; f.x = 3; return f.x == 3 ? 0 : 1; }

    pascal26:4: error: C: no member named 'x' in this struct/union

Without the `#include <stdlib.h>`, or with the typedef renamed, it compiles
and returns 0. crtl's <stdlib.h> does not declare FILE; the auto-pulled
crtl/src/stdlib.c reaches <stdio.h>, whose `typedef struct _IO_FILE FILE`
replaces the program's entry (crtl registration is not armed for the
conflict check, see AddCTypedefEx).

In GRUB the same thing happens in the other direction: inside
crtl/src/stdio.c, `FILE *s` is GRUB's `struct grub_file`, so `s->fmem` and
`s->rlen` are missing.

## Direction

The typedef counterpart of bug-c-crtl-sources-share-their-header-tags-with-the-program:
a name typedef'd differently by the program and by a crtl source gets a
crtl-side entry, chosen when CDeclIsFromCrtl is true for the token. The
program's entry stays the program's.

## Resolution (2026-12-10)

Fixed in both orders. FindCTypedef sends a crtl-side token (CDeclIsFromCrtl:
the auto-pulled crtl sources; a crtl header the program includes itself is
the program's tokens) to the entry under CTypedefSplitPrefix + name when the
name is split. AddCTypedefEx splits a name when:

- a crtl source defines it differently from an entry a program typedef
  statement made (CTypedefFromProg), or
- the program redefines differently an entry crtl's tokens made
  (CTypedefFromCrtl). The pulled source is spliced in at the include point,
  but its function bodies are parsed later. CTypedefMoveToCrtl copies crtl's
  entry to the split key, and the program's definition then takes the plain
  name.

Tests: test/c_crtl_typedef_split_after.c and test/c_crtl_typedef_split_before.c
(exit 42, as gcc).

GRUB 2.14 x86_64-efi host tools: all 33 files of the int64_t item compile.
The 2 others in that replay's failure list need --threadsafe for <pthread.h>.
