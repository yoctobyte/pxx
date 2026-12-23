---
prio: 75
track: C
status: done
summary: "FIXED 2026-12-23. Every C enum was a signed int. gcc makes one without negative values unsigned int, so `e - 1 < 0`, `e > -1`, `(long long) (e - 1)`, `e >> 31` and `e-- ; e > 5` silently differed; an enum whose values need 64 bits was cut to 32."
---

Found by comparing the types of 880 expressions with gcc (_Generic and sizeof).

**Enums.** `CEnumTypeOfBody` picks unsigned int, int when a value is negative, or a
64-bit type when the values need it. The tag table that C23's `enum E : T` already
used (CEnumFixedTag) records every tagged enum with a body: it grows, is hashed, and
a block drops its own tags at its end. A tag not defined yet is unsigned int. An
enumerator stays an int when it fits. Bit-fields follow the same type (a tagged enum
with a negative value was wrongly unsigned there).

**sizeof.** `sizeof (*p ? *p : 0L)` and `sizeof (*p ^ 1LL)` were 4: the arm for `*p`
ignored what followed (CSizeofStarOperandIsWhole). `sizeof ({ ... })` and
`sizeof (({ ... }))` did not compile. `sizeof (b++)` of a _Bool was 4.

**_Generic.** `p++`, `p = q`, `p += n` and `(a, p)` matched no pointer type; _Bool and
long double were "unknown", which is also what `void` is, so `_Bool *` met `void *:`;
`p - q` was unknown; a global `long long` and most expressions of one read as `long`.

Left: `(long long) 1` as a _Generic operand is `long`; `__builtin_expect (c, 1)` has
c's type, not long; on arm32 `long double` is `double` to _Generic.

Test: test/c_enum_types_and_expression_types.c, the same as gcc on x86-64, i386,
riscv32 and aarch64.
