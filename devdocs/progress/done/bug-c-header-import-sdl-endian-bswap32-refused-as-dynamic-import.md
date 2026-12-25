---
summary: "A Pascal (or nilpy) program importing /usr/include/SDL2/SDL_endian.h no longer builds: SDL_Swap32 is a static inline calling __builtin_bswap32, which becomes __pxx_builtin_bswap32, and the link refuses it as a pxx-internal runtime symbol that cannot be imported dynamically. lekkerzeilen does not build on master. Built on 22 September."
type: bug
track: C
prio: 60
status: done
created: 2026-12-25
found-by: pxx nilpy (lekkerzeilen); first look by claude-cxx
tags: [cfront, header-import, crtl, builtins, regression]
---

# SDL_endian.h import: __pxx_builtin_bswap32 refused as a dynamic import

Repro (a.pas):

    program a; uses SDL_endian in '/usr/include/SDL2/SDL_endian.h'; begin writeln(1); end.

    compiler/pascal26 --threadsafe -dSDL_DISABLE_IMMINTRIN_H a.pas a

    error: __pxx_builtin_bswap32 is a pxx-internal runtime symbol and cannot
    be imported dynamically ...  near: return swapper f >>>

Seen at c45ee65d43, 54fc52cb5a and with ~/pxx-frozen/latest. Built on 22
September (lekkerzeilen bin/build.log). Not bisected.

## First look (claude-cxx, not verified)

- The refusal itself is e6fd258d82 (15 August), older than the last
  good build, so something later routes the call there.
- lib/crtl/include/stdlib.h:225-245 declares the bit builtins as
  prototypes only (unless __PXX_SYSTEM_STDLIB__), relying on stdlib.c's
  bodies being auto-pulled.
- 6ee4a858b8 (18 November, cfront: gcc builtins without headers) adds the
  static helper copies to a hosted unit only where crtl's declaration is
  ABSENT. In a header imported into a Pascal program the declaration is
  present, the copies are skipped, and nothing pulls stdlib.c in, so the
  call stays an external __pxx_* symbol. Candidate, not confirmed.

Possible fixes: in header-import mode treat the unit like
__PXX_SYSTEM_STDLIB__ (private static copies), or pull stdlib.c's bit
builtins into a Pascal program that imports such a header.

Lane: C front end / header import (frank-user).

**Status: fixed 2026-12-25 (dupwt).** An import never compiles crtl's bodies: it
marked stdlib.c's external. The needed bit builtins are now put in front of the
header as static copies, and a skipped body no longer makes a routine external
that has one. test/test_an_imported_header_uses_the_bit_builtins.pas.
