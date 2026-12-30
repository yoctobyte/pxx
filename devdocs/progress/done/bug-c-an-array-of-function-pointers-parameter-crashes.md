---
prio: 60
type: bug
status: done
---
# C: an array of function pointers as a parameter called the wrong address

`static int f(void (*f[2])(int *), int i) { ... f[i](&r); }` crashed on every
target. The parameter kept the element type left behind by the last parameter
of the function pointed to, here `int`: `f[1]` read at byte 4, `f++` moved by
one. With a `char`, `short` or struct parameter the step was that type's size.
On a 64-bit target a callback with an 8-byte last parameter happened to work, and so did the
typedef spelling (`VT f[2]`) and `void (**f)(int *)`.

Fix: the element is a pointer (cparser.inc, where the signature moves to the
element). `(*f[][2])(..)` now keeps its row length too.

Test: c_an_array_of_function_pointers_as_a_parameter, on x86-64, i386, aarch64 and riscv32 (checked by hand on arm32).

Still refused, with an error: a call through a call that returns
`int (**)(int)`, and a local `(*c[2][2][3])(..)` with three levels of braces
(both fine at file scope or through a typedef).
