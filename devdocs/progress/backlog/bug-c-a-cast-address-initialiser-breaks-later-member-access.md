---
title: "C: after `long v = (long)&c;` at file scope, every later member access is a parse error"
track: c
prio: 55
type: bug
status: open
created: 2026-12-24
found-by: pxx2 (feature-aarch64-kernel-mode-codegen, writing a test)
owner:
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
