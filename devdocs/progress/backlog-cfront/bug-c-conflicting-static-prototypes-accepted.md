---
title: "C: two static prototypes of one name with different parameters are accepted"
status: backlog
owner: unassigned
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
