---
title: --redefine-syms=FILE and --redefine-sym=OLD=NEW -- objcopy's exact-name rename, done by pxx
status: done
owner: claude-dupwt
prio: 60
area: backend/linker
created: 2026-12-04
found-by: feature-nodisx-linux-gpu-drivers-built-by-pxx (building the GPU drivers on site)
---

# --redefine-syms=FILE, --redefine-sym=OLD=NEW

Rainyday's GPU drivers (drivers/gpu/Makefile) run
`objcopy --redefine-syms=redefine.syms` on every driver archive and on
bochs's objects, plus `objcopy --redefine-sym vmap=lkpi_vmap_unused
--redefine-sym vunmap=lkpi_vunmap_unused` on linux_page.o. The 20 names in
redefine.syms move the FreeBSD kernel's malloc/printf/strdup family
(definitions and callers) to `bsd_*`, so they do not meet libc's. Rainyday
compiles its drivers on the target (docs/gpu.md), and there is no objcopy
there.

pxx now does the same on its own finished object, beside
`--rename-globals` in ObjRenameGlobals (elfwriter.inc):

- `--redefine-sym=OLD=NEW`, repeatable;
- `--redefine-syms=FILE`, objcopy's file format: `OLD NEW` per line, '#'
  starts a comment. pxx also takes blank lines, leading white space and a
  comment after a pair. objcopy 2.46 refuses all three, so a file that
  works with objcopy works with pxx.
- Every named symbol called OLD is renamed: defined or undefined, and of
  any binding (locals too), as objcopy does. SECTION and FILE symbols are
  never renamed.
- A name in the map is not also given the `--rename-globals` prefix.
- A malformed pair is refused with the file and line.

Use it on `--shared-runtime` objects, as the GPU build does. A default
object carries its crtl, and the map would rename crtl's own malloc too.

The new names in the probe are the ones objcopy gives the gcc object of the
same source (`T bsd_malloc`, `U bsd_printf`, `t drv_helper`).

Row c_redefsym26 (test/c_redefine_syms_driver.c, _host.c, .syms):
- the names;
- a link where the driver's renamed malloc and the host's crtl malloc both
  run;
- a refused map.
On the compiler from before this change, the row fails with "unknown
option". The c_rnglob26 row (--rename-globals) still passes.
