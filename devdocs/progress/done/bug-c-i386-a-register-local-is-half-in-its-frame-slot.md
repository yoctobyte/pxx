---
prio: 80
type: bug
status: done
---

# C, i386: a local moved to a register stayed in its frame slot for part of the function

Found and fixed 2026-12-30. Since 3da1b72f23 (2026-12-29), so also in pin v457.

I386ShrinkBody shortened `sub esp, imm32` first, leaving three dead zero
bytes, and I386RlPromote then decoded the body again: out of step, it missed
the accesses in the first stretch, which kept the slot while the rest used
esi. A loop counter never reached its test; strtof and strtold crashed in
every i386 C program built at -O1 and up. The pass runs before the patch now,
and gives up when its walk does not end at the end of the body.

Test: test/c_i386_a_loop_counter_in_a_register_reaches_its_test.c. The rows c_long_double_x87_storage, c_crtl_toybox_surface and
c_crtl_pathb_libs (i386) were red with it and pass.
