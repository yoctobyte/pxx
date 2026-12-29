---
prio: 60
type: bug
status: done
---

# C: a function pointer with a callback parameter got the callback's signature

Found and fixed 2026-12-29 (batch 236), by the argument-count check on Linux's
init/initramfs.c. CParseFnSigGroup collects parameters in globals, and a
parameter that is itself a function pointer collected its own there:
`double (*)(double, int, long (*)(void *, unsigned long), double)` took the
inner list's count, types and `...`. Calls passed arguments wrongly without a
message; the test program crashed. The outer list is now saved around each
parameter. Same output as gcc on x86-64, i386, aarch64, arm32 and riscv32.

Test: c_callback_parameter_keeps_the_outer_signature.
