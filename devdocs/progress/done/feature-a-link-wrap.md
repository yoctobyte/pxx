---
title: pxx --link --wrap=SYM (ld's symbol wrapping)
status: done
owner: claude-dupwt
prio: 60
area: backend/linker
created: 2026-12-04
found-by: feature-nodisx-linux-gpu-drivers-built-by-pxx (building the GPU drivers on site)
---

# pxx --link --wrap=SYM

Rainyday's drmhost link (drivers/gpu/Makefile) passes
`-Wl,--wrap=linux_pci_register_driver -Wl,--wrap=linux_pci_register_drm_driver`.
The drivers are meant to be compiled and linked on the target, with pxx
and no binutils (docs/gpu.md there), so `pxx --link` needs `--wrap`.

ld's rule, now pxx's (`ElfLnkWrapName`, elfreader.inc):
- an UNDEFINED reference to SYM binds to `__wrap_SYM`;
- an undefined reference to `__real_SYM` binds to SYM;
- definitions are not touched, so a call SYM's own object makes to SYM is
  not wrapped.

The mapping is applied where the linker registers an object's symbols and
again where it resolves a relocation. Those are the only two places object
symbol names reach the global table. `--wrap=SYM` is repeatable and, like
`-o`, comes before the objects.

Row c_lwrap26 (test/c_link_wrap_main.c, _lib.c) prints "1002 12", as
`gcc -Wl,--wrap=reg` does. Without `--wrap`, the link fails with
"undefined reference to '__real_reg'". The compiler from before this change
fails the row with "unknown option".
