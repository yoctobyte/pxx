---
summary: "Including a crtl header pulls its impl (crtl/src/<name>.c) into the unit, and the macros the impl's own includes define stay visible to the program afterwards. `#include <stdio.h>` (or <stdlib.h>, <time.h>, <sys/types.h>) leaves _POSIX_VERSION defined, because time.c includes <unistd.h>; with gcc and glibc it is undefined until the program includes <unistd.h>. cmake's bundled librhash picks its aligned allocator on `_POSIX_VERSION >= 200112L`: under pxx rhash.c calls rhash_px_aalloc, util.c (which sees no _POSIX_VERSION) does not define it, and bin/cmake does not link. Probably any feature test on a POSIX macro is affected."
type: bug
track: C
prio: 50
status: done
created: 2026-12-23
found-by: claude-dupwt (cmake through pxx)
tags: [crtl, preprocessor, c-frontend, cmake]
blocked-by: []
---
# A crtl impl pull leaks its headers' macros into the program

## Reproduce

```c
#include <stdio.h>
int main (void) {
#ifdef _POSIX_VERSION
  return 1;   /* pxx */
#endif
  return 0;   /* gcc + glibc */
}
```

`scratchpad/hdrleak.py TREE _POSIX_VERSION HDR...` (claude-dupwt's tool)
found the leak in sys/select.h, sys/types.h, sys/time.h, time.h and
signal.h. stddef.h, stdint.h, sys/_types.h, endian.h and
pxx/pthreadtypes.h are clean. time.h itself includes only stddef.h and
sys/_types.h. Its impl, lib/crtl/src/time.c, includes <unistd.h>, which
defines `_POSIX_VERSION 200809L`.

## Why

CPFindMacro hides the PROGRAM's macros while an impl is pulled
(CPMHideLo..CPMHideHi, CPMacroVisibleInCrtl), but nothing goes the
other way. Whatever the impl and its headers define is still there when
the program's own text resumes. That includes the include guards, so
the program also gets declarations it never included.

## Where it bit

cmake 4.x's Utilities/cmlibrhash/librhash/util.h:

```c
# if !defined(NO_POSIX_ALIGNED_ALLOC) && (_POSIX_VERSION >= 200112L || _XOPEN_SOURCE >= 600)
#  define HAS_POSIX_ALIGNED_ALLOC
#  define rhash_aligned_alloc(alignment, size) rhash_px_aalloc(...)
```

rhash.c includes <stdio.h> (through rhash.h) before util.h, so it sees
_POSIX_VERSION and calls rhash_px_aalloc. util.c includes util.h first.
There `#if defined(HAS_POSIX_ALIGNED_ALLOC)` around the definition is
false, so the function is never defined. Under g++ neither unit sees the
macro and both use the generic allocator. The result is the link error
`undefined reference to rhash_px_aalloc` in bin/cmake.

## Fix directions (not chosen)

1. Pull impls at the end of the translation unit instead of at the
   outermost header's end. Nothing an impl defines can reach the program
   then. The cost: an impl's static helpers come after the program's
   code, so check what an impl must provide to the program before that
   point (inline functions? none should).
2. Snapshot the macro table before a pull and tombstone what the pull
   added afterwards. The include guards go too, so a later `#include
   <unistd.h>` by the program reads the header again (guarded by its own
   tag). Check that the impl-dedup register still keeps the impl from
   being pulled twice.
3. Make crtl headers and impls avoid feature macros on each other. This is
   fragile and only treats the symptom.

Direction 1 looks cleanest. It touches every C build (busybox, toybox,
gcc, the Rainyday kernel), so it needs the C rows and a self-build at
least.

## Done 2026-12-23 (claude-dupwt)

A fourth way, because reading a header twice (2) would declare its types twice
and pulling at the end (1) moves every impl. A macro defined during a pull is
hidden from the program (CPMHidden) and knows the header that defined it
(CPMOwner). When the program includes that header, whose guard then skips the
body, its macros become visible, and those of the headers it includes
(CPRevealHeader). A header that skipped a definition because another had made
it (`#ifndef SEEK_SET`) shows that one too.

Types and functions of the impl's headers are still declared; only macros are
private. Test: c_crtl_impl_macros_stay_private. `--shared-runtime` objects
never pulled an impl, so toybox, busybox, curl and the other recipes already
built without the leak.
