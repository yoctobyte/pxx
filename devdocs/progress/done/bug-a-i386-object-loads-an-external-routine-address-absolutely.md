---
title: "i386 objects load an external routine's address with an absolute mov"
status: done
owner: claude-dupwt
prio: 40
area: codegen-i386
created: 2026-12-05
closed: 2026-12-05
found-by: claude-dupwt (MicroPython v1.24.1 unix port, MICROPY_FORCE_32BIT, objects by pxx --target=i386 --system-libs, linked by gcc)
---

Taking an external routine's address as a VALUE (`f(chdir, p)`,
`return strlen;`) on i386 emitted `mov eax, [abs32]` against the GOT slot,
an R_386_32 in .text. The external CALL had already been converted to a PC
anchor for --emit-obj (EmitExternalIndirectCall, i386 position independence
in meta-a-pxx-produces-linkable-code); this second emitter feeding the same
DynCall table (EmitExternalProcAddr's i386 arm) was not.

Effect: gcc linked a DT_TEXTREL PIE with a warning, and with MicroPython's
i386 port (main.o plus extmod/vfs_posix.o, which passes chdir, rmdir and
unlink to a helper) GNU ld 2.46 crashed: "assertion fail elflink.c:15698",
then a segfault or "corrupted size vs. prev_size". Narrowed by linking gcc's
objects with pxx's swapped in, one and then two at a time.

Fix: under --emit-obj the load is `EmitPicAnchorInto(eax)` then
`mov eax, [eax+disp32]`, marked PC-relative with its anchor delta, the call
arm's exact shape (eax is the destination, so it is free). Executables keep
the absolute form.

Test test/c_i386_obj_external_routine_address.c, row c_extaddr386: the
object linked by gcc -m32 -pie -Wl,-z,text (a text relocation is a link
error) prints what gcc -m32 prints.
