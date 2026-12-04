---
slug: bug-a-default-emit-obj-objects-each-keep-private-crtl-state
track: A
prio: 60
type: bug
status: done
closed: 2026-12-04
owner: pxx2
created: 2026-11-25
found-by: Nodisx toybox recipe (claude-pxx), 4 UTF-8 tests failing until --function-sections
tags: [emit-obj, link, crtl, object-model]
blocked-by: []
summary: "Two default --emit-obj objects (one .text, no --function-sections) linked together each keep THEIR OWN copy of crtl's file-scope static state -- about 91 variables: the stdio FILEs, strtok's cursor, the rand seed, getopt, the per-thread locale/ctype. srand in one object does not seed rand in another, strtok(NULL) in the second object segfaults, uselocale in one is invisible to wcwidth in the other. This contradicts the 2026-11-14 decision (decide-a-is-a-pxx-object-a-self-contained-runtime-or-a-translation-unit): self-contained objects are emitted MERGEABLE, one copy of the code AND one copy of the state. --function-sections objects behave (every call binds by symbol to the first object's copy), which is the recipes' workaround, not a fix."
---

# Default objects each keep private crtl state

## Repro (gcc is the reference)

`c.c`:

```c
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static void bye(void) { puts("atexit handler from c.o ran"); }
void seed(void) { srand(12345); atexit(bye); }
char *tok1(char *s) { return strtok(s, ","); }
```

`d.c`:

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void seed(void); char *tok1(char *);
int main(void) { char buf[] = "a,b,c"; int r1, r2;
  seed(); r1 = rand(); srand(12345); r2 = rand();
  printf("rand after srand in other unit matches: %d\n", r1 == r2);
  { char *t1 = tok1(buf); char *t2 = strtok(NULL, ",");
    printf("strtok continues across units: %s %s\n", t1, t2 ? t2 : "(null)"); }
  return 0; }
```

```
pascal26 --emit-obj c.c c.o; pascal26 --emit-obj d.c d.o
pascal26 --link -o p c.o d.o; ./p
```

gcc: matches 1, `strtok continues across units: a b`, the handler runs.
pxx default objects: matches 0, strtok(NULL) segfaults. With
`--function-sections` on both: same as gcc.

The locale variant (a.c calls `uselocale` on a UTF-8 locale, b.c calls
`wcwidth`/`mbrtowc`) is what broke toybox: main.c sets the locale, fold.c
reads the per-thread ctype through its own private copy, still "C".

## Why

A default object has one `.text`; calls inside it are baked rel32, and
crtl's file-scope `static`s are LOCAL symbols in its own `.data`/`.bss`. The
link binds GLOBAL names to the first definition, but each object's code still
reads its own locals. With `--function-sections` every cross-function
reference is a relocation and the losing copies' sections drop, so the state
is single by accident of GC, not by construction.

## What the decision asks for

Self-contained objects, mergeable: crtl's state must be exported (weak /
COMDAT) so N objects agree on ONE copy. Options, measured cost first:

1. Make `--function-sections` the default for `--emit-obj` (cheapest; the
   section machinery is already proven, feature-a-every-emit-obj-object-links-its-own-full-copy-of-crtl-so-n-objects-cost-n-runtimes).
   Needs the local statics that crtl reaches through internal calls to be
   either weak globals or reached only through relocated code.
2. Promote crtl's file-scope statics to weak hidden globals with a reserved
   prefix in the object writer, so every object's copy binds to one.

Test: the c.c/d.c pair (and the locale pair) as a test-core row, default
objects, expected = gcc's output.

Related: `--shared-runtime` objects had a twin (their weak builtin-RTL copies
won over rt.o's, so atexit drained an empty table); fixed by loading the
runtime object first.

## Fixed (2026-12-04, pxx2): option 2, in the object writer

crtl's file-scope statics are exported WEAK under a reserved name,
`__pxx_crtl_static.<name>` (ObjDataIsRuntimeStatic, ObjNameRuntimeStatics in
elfwriter.inc). The `.` keeps the name out of C's spelling space. Every
reference to an exported definition already names its symbol
(ObjDataExportSymForOff), so each object's own copy of srand, rand or strtok
now reads the ONE copy the link keeps.

atexit was a second, separate case. Its table lives in the builtin RTL unit
pxxcio (gAtExitFns/Cap/Count), not in crtl. A handler registered in the
second object was not run by the first object's exit. pxxcio's unit globals
are shared the same way; that unit has no initialisation section.
builtinheap stays per object, because its initialisation runs in every
object. Cross-object malloc/free was measured and is already correct: 2000
blocks allocated in one object and freed in the other, none corrupted, both
before and after the change.

ESP stays private (ObjRuntimeIsPrivate), as before.

Measured, against gcc's build of the same pair:
- pxx --link with either object first: identical.
- gcc -no-pie link of the x86-64 objects: identical.
- i386 objects linked by gcc -m32: identical. Before the fix the rand
  match was 0 and strtok(NULL) segfaulted.

Test: test/c_objects_share_crtl_state.c plus
test/fixtures/crtl_state_other.c, rows cobjst_mo, cobjst_om and cobjst_ld
in test-core. The test covers rand/srand, strtok, uselocale with wcwidth,
and atexit.

Found on the way and filed separately:
bug-c-a-user-global-named-like-a-crtl-static-reads-crtl-s-value. A user's
`int ctype_tab = 42;` reads crtl's static of that name, even in a
single-file program. This was already true before this fix and is not
caused by it.
