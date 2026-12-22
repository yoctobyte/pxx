---
title: "C: two static prototypes of one name with different parameters are accepted"
status: done
owner: claude-dupwt
area: c-frontend
---

# C: conflicting prototypes are not an error

```c
static void f(int *);
static void f(int *, long *);
```

pxx's C stage accepts both declarations, and calls go to one of them.
gcc rejects this ("conflicting types for 'f'"). The C++17 frontend
emitted exactly this when two constructor template specializations
shared a mangled name (fixed in
bug-c-cxx17-converting-ctor-templates-ge-in-targs-delegating-ctors). The
program then compiled and printed garbage instead of failing to build.
An error here would have turned a silent miscompile into a build failure.

## Fixed (claude-dupwt, 2026-12-22), narrowly

The C proc registration refuses a second `static` prototype in the same
module whose parameter count differs from the first: "conflicting types
for 'f' (1 parameters, then 2)". Narrow on purpose: both static, both with a
non-empty list, neither variadic. So `f ()` against `f (int)` stays
accepted (gcc 15 refuses that under C23), as do different types with the
same count. Checked: the repro is refused; repeated, (void) and variadic
prototypes compile and run as gcc's. No row (an expected-failure row type
was not set up; owner's quick-check rule).

