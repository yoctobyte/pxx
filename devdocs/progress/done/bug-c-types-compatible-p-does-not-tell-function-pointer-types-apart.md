# C: __builtin_types_compatible_p does not tell function pointer types apart

`__builtin_types_compatible_p(int (*)(void), long (*)(long, int))` is 1;
gcc says 0. The type key (CParseOneTypeKey) marks a function pointer with
`f` and its kind, but carries no signature: every function pointer type is
"compatible" with every other.

```c
typedef int (*initcall_t)(void);
static long two(long a, int b) { return a * b; }
_Static_assert(!__builtin_types_compatible_p(initcall_t, __typeof__(&two)), "differs");
```

pxx fails the assertion. The signature identities differ in kind (a typedef
carries a signature index, `&fn`/`fn` the proc index), so comparing them
needs one shape of signature first (return type plus parameter types).

Code that only checks that a function matches (Linux's
`__same_type(initcall_t, &fn)`) is unaffected; code that picks a branch on a
mismatch (`_Generic`-style dispatch on function pointers) would be wrong.

Found during goal-compile-linux-tinyconfig (c_typeof_address_of_function).

## Fixed (2026-12-27)

A function pointer keys by its signature: the return kind and each
parameter's kind (CParseOneTypeKey). Test:
c_types_compatible_p_on_function_pointers. Pointee types of pointer
parameters are not compared (TParam has the kind only).
