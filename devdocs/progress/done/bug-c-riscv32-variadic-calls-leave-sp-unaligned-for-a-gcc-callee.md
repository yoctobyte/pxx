---
slug: bug-c-riscv32-variadic-calls-leave-sp-unaligned-for-a-gcc-callee
track: C
prio: 60
type: bug
status: done
created: 2026-12-30
summary: "riscv32 / ESP32-C3: a long long or double in the variadic tail of a call to a gcc-built function could be read one word off."
---

# riscv32: variadic calls left sp unaligned for a gcc-built callee

A variadic function built by gcc or clang finds a `long long` or `double` in its tail by
rounding the argument's address up to 8. That needs sp to be 16-aligned at the call, as the
RISC-V ABI says. pxx pushes argument words and called with sp at any multiple of 4, so with
more than eight words (or inside an expression with something pushed) the callee read one
word off. pxx's own `va_arg` counts offsets and never noticed. On the ESP32-C3 this is a call
from pxx C into IDF's printf-like functions.

A call to an external or indirect variadic function whose tail holds an 8-aligned argument
is now made with a 16-aligned sp. Other calls are unchanged.

Checked with random signatures of scalars against clang, both directions: 4 seeds of 120
functions on riscv32, 2 on arm32. Test: `tools/c_objects_cross.sh`
(`test/c_objects_variadics_{a,b}.c`).
