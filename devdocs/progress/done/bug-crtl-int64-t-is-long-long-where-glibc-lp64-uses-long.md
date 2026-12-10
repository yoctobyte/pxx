---
slug: bug-crtl-int64-t-is-long-long-where-glibc-lp64-uses-long
track: C
prio: 35
type: bug
status: done
owner: pxx2
created: 2026-12-04
found-by: pxx2 (GRUB 2.14 host-tools census)
tags: [crtl, stdint, abi]
summary: "crtl's <stdint.h> has int64_t/uint64_t as (unsigned) long long on every target. glibc on LP64 (x86-64, aarch64) uses (unsigned) long. Same size, different type: a program that typedefs uint64_t to its own `unsigned long` type (GRUB's posix_wrap/sys/types.h, `typedef grub_uint64_t uint64_t`) is refused for a conflicting typedef, as gcc would refuse it against crtl too. 33 GRUB host-tool compiles. A decision for the owner: it changes PRId64 (\"lld\" -> \"ld\"), pointer compatibility and _Generic for every program."
---

# crtl's int64_t is `long long` where glibc LP64 uses `long`

Measured 2026-12-04 in the GRUB 2.14 x86_64-efi host-tools replay (crtl
headers, not --system-libs): 30 files stop at

    conflicting types for typedef 'uint64_t'
      in: grub-core/lib/posix_wrap/sys/types.h
      near: typedef grub_uint64_t uint64_t

and 3 at the same line for int64_t. GRUB's grub_uint64_t is `unsigned long`
when GRUB_CPU_SIZEOF_LONG == 8. glibc's uint64_t is `unsigned long`
there too, so the gcc build is consistent. crtl's is `unsigned long long`.

pxx's refusal is right. A typedef repeated with a different type is an
error in gcc as well. The difference is crtl's choice of type.

## What a change would touch

- `<stdint.h>` int64_t/uint64_t (and int_least64/fast64, intmax_t?), on
  LP64 targets only, so x86-64 and aarch64.
- `<inttypes.h>` PRI*64/SCN*64 from "ll" to "l", in step.
- Every program that mixes `uint64_t *` with `unsigned long long *` without
  a cast. Harmless in gcc's C (a warning), but pxx may check more strictly.
- crtl's own sources, where they assume the identity.

Not changed in passing for that reason.

## Resolution (2026-12-10)

Owner's decision: follow the standard. On LP64 (`__LP64__`: x86-64 and
aarch64 Linux), crtl's int64_t/uint64_t, int_least64/fast64 and
intmax_t/uintmax_t are now `long`/`unsigned long`, the 64-bit and MAX
PRI/SCN macros use "l", and INT64_C and friends use the L/UL suffixes, as
glibc does (`__WORDSIZE == 64 ? long : long long`). ILP32 and LLP64 targets
keep `long long` and "ll". One switch, `__PXX_I64`/`__PXX_PRI64`, in
stdint.h and inttypes.h. The compiler's gcc predefines already agreed:
`__INT64_TYPE__` is `long int` on the 64-bit hosted target and `long long`
on 32-bit hosted and ESP.

- `test/crtl_inttypes.c` asserts the table per data model (W64), and
  returns 42 on x86-64 and under qemu on i386 and arm32.
- A probe of PRId64/PRIu64/PRIdMAX/SCNd64/INT64_C/_Generic prints the same
  output as gcc+glibc. In C++, `f(int64_t, uint64_t, long long)` mangles
  `_Z1flmx`, as g++ does.
- A program's own `typedef long long int64_t` meets crtl's `long` in two
  ways. Through an auto-pulled crtl source
  (test/cswitch_unsigned_negative_case_b374.c), which is a separate
  translation unit: handled by bug-c-crtl-source-typedefs-leak-into-the-program.
  And after <stdio.h>, which reaches all of <stdint.h> through crtl's
  <sys/types.h>, where glibc's <stdio.h> exposes no int64_t
  (test/c_own_int64_after_stdio.c): a rank-only redefinition of an entry from
  a crtl header is allowed, and the program's definition wins. A genuinely
  different type is still refused.

GRUB 2.14 x86_64-efi host tools: the 33 typedef conflicts are gone. 3 of
those files compile. The other 30 now stop at the next, pre-existing wall:
`no member named 'fmem'` in crtl/src/stdio.c. GRUB's posix_wrap
`typedef struct grub_file FILE` and crtl's own `FILE` share one typedef
table, because auto-pulled crtl sources are spliced in at the include point
and their typedefs are not split per side the way tags are (CTagKeyFor).
Fixed by bug-c-crtl-source-typedefs-leak-into-the-program: all 33 compile.
