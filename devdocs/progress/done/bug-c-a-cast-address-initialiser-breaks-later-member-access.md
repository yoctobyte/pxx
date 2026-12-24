---
title: "C: after `long v = (long)&c;` at file scope, every later member access is a parse error"
track: c
prio: 55
type: bug
status: done
created: 2026-12-24
found-by: pxx2 (feature-aarch64-kernel-mode-codegen, writing a test)
owner: dupwt
---

# C: a cast address initialiser breaks every later `.` and `->`

```c
struct S { int a; };
struct S s;
int c;
long v = (long)&c;
int main(void) { return s.a; }
```

`pascal26:5: error: stray token at top level (not a declaration): 'a'`

The pinned compiler and current master both fail. x86-64, aarch64, plain and
`--freestanding` alike. A `long v = 3;` or `int *v = &c;` in the same place
is fine; `(long)(&c)`, `(unsigned long)&c` and `(long)&c + 0` all fail.
Once it has happened, `.` and `->` fail
everywhere after it in the file: on a global, on a local struct, through a
pointer, and with another declaration in between. So some parser state that
the initialiser sets is never reset.

i915 and Linux use `(kernel_ulong_t)&info` inside braced tables (that works:
bug-c-freestanding-address-in-an-integer-member). Here it is the scalar
global form.

## Acceptance

The program above compiles and returns 0 (gcc: same). Add a row with `s.a`,
`p->a` and a local's member after such a global.

## Fixed 2026-12-24 (dupwt)

`(long)&c` went to the constant folder's offsetof walk, which looks for a type
and a member path and ran past the `;` to the next `.` or `->` in the file. The
folder now reads just the designator, and the walk stops at `;`, `}` and an
unmatched `)` or `,`.

That left a silent 1 in the integer. An integer global whose value is an
address (also `(long)array` and `(long)function`, which gave 0) is now stored
at start-up like a pointer's, and so is an integer array with such an element.

Tests: test/c_integer_global_holding_an_address.c,
test/c_integer_array_holding_addresses.c.
