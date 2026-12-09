---
title: "C++17: va_arg unsupported (node kind 76), a va_list local emitted as a struct the C stage does not know, vprintf(f, ap) not viable"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: va_arg and va_list

gcc's c-common.cc, pretty-print.cc, opts-common.cc, c-objc-common.cc and
others stopped at their first `va_arg`:

1. **`__builtin_va_arg (ap, T)`**: sema analysed the type operand as an
   expression ("node kind 76 not supported"). Type operands of builtins are
   now resolved, not analysed. `va_arg` gets type T (and `__builtin_bit_cast`
   the type of its type operand, `__builtin_offsetof` the type unsigned long).
   The va_list operand of `__builtin_va_*` is not decayed. The emitter spells
   T in C.
2. **The va_list local reached the C stage as the frontend's own class**
   (`struct cx13__pxx_va_elem l[1]`). The C stage lowers va_start/va_arg
   only on crtl's `__pxx_va_elem` ("invalid symbol in lea"). That class is
   now spelled `__pxx_va_elem`, with no definition of its own, and the crtl
   stdarg include follows it into the emitted C.
3. **`vprintf (f, ap)`**: `__builtin_va_list` written after crtl's
   <stdarg.h> had declared it a typedef was still parsed as the builtin
   trait type. `__gnuc_va_list` (vprintf's parameter) and `va_list` were
   therefore different types. The typedef now wins.

Test: `test/cpp17/va_arg_and_va_list_params.cpp` in the `--cxx17` row.
