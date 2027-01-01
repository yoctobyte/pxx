---
summary: crtl printf used alloca for long precisions; wasm32 has none, so every printf trapped
type: bug
prio: 90
track: C
status: done
---
d198eec780 gave `%.300f` its room with `__builtin_alloca`. wasm32 has no alloca:
`__crtl_vformat` and `__crtl_gtoa` were compiled as `unreachable`, and any C
program that printed stopped there. On i386 and xtensa a function with alloca
aligns the stack at every call it makes, so the C runtime grew (a windowed
xtensa object with the whole runtime no longer reached strftime) and
`-mpreferred-stack-boundary=2` showed alignment code it must not have.

The long buffers come from the heap now and are freed after the directive, as
glibc does. Up to a precision of 200 nothing is allocated.

Rows that were red: c_wasm32_float_literals, c_wasm32_variadic,
c_call_with_hundreds_of_arguments, c_long_double_binary128_storage,
c_pty_family, test_nilpy_print_to_stderr,
c_i386_calls_with_a_four_byte_stack_boundary, check_xtensa_posix_main,
check_xtensa_shared_runtime.
