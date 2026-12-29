# bug: an array parameter of a function-type typedef does not decay

Reported 2026-12-29 by the Nodisx session (ntfs-3g's ntfsresize).
`typedef int (h_t)(..., va_list ap)` used as `h_t *handler`
(include/ntfs-3g/logging.h) passed the va_list by value: three pushes of
the 24-byte __pxx_va_elem block as the 7th argument, where the callee reads
a pointer. vfprintf took gp_offset for the pointer and segfaulted. The
pointer form `typedef int (*h_t)(..., va_list)` was already right
(bug-c-an-array-parameter-of-a-function-pointer-does-not-decay, dropbear).

Not va_list as such: any array-typed parameter (a typedef'd array of
struct, `typedef struct pt one_pt[1]`) in a function-TYPE typedef kept its
array type. The function-type typedef path (cparser.inc, the ftPTypes
loop) collects its own parameter list and had no decay.

## Fixed (2026-12-29)

The ftPTypes loop decays an array typedef parameter and `T a[]` / `T a[N]`
after the name to a pointer, as the function-pointer path does
(C 6.7.6.3p7).

Test: c_an_array_parameter_of_a_function_type_typedef_decays (a va_list,
a typedef'd struct array and `int r[]`, through `fn *`; old compiler
segfaults at -O0 and -O2).
