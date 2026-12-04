---
title: "crtl: strcasecmp and strncasecmp linkable, strtoq and strtouq added"
status: done
owner: claude-dupwt
prio: 60
area: crtl
created: 2026-12-04
found-by: feature-nodisx-linux-gpu-drivers-built-by-pxx (pxx --link of drmhost-virtio)
---

# crtl: strcasecmp/strncasecmp linkable, strtoq/strtouq

The first `pxx --link` of a whole drmhost-virtio (crtl as the runtime, no
glibc) stopped on three undefined references: strcasecmp, strtoq and
strtouq. FreeBSD's kernel sources, compiled `-nostdinc` for Rainyday's GPU
drivers, declare these themselves and never include crtl's <strings.h>.
glibc exports them; crtl did not:

- strcasecmp and strncasecmp were STATIC bodies in <strings.h>, so nothing
  could link against them. They are now extern, in a new src/strings.c, and
  <strings.h> is registered in runtime_all.h. bcmp, bcopy, bzero, index,
  rindex and ffs keep their static bodies, because of the header's note on
  bcmp binding by name to a Pascal routine.
- strtoq and strtouq, BSD's names for strtoll and strtoull, are now in
  stdlib.c.

With these, drmhost-virtio links: 203 kernel and driver objects and 5 host
objects, 2.1 MB static.

Row c_strcq26 (test/c_crtl_strcasecmp_strtoq_without_a_header.c) compares
against gcc in three ways: one compile, i386, and a `--shared-runtime`
object through `pxx --link`. The compiler from before the change fails it:
"crtl does not define strcasecmp ...", then the --link fails.
Rechecked: ccrtlstrings26, ccrtlstrict26 (the strict-ISO `index` gate),
cexternal_proc_addr_callable26, c_crtlmacros26, c_xappgaps26 (x86-64 and
i386), cstrings_bsd. Also run on aarch64 under qemu.
