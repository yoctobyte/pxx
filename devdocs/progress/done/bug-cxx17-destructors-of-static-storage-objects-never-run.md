---
title: "C++17: destructors of objects with static storage duration never run"
status: done
owner: claude-pxx
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12 (CxgStaticDtor: registered with the pxx runtime's __pxx_atexit after construction). `struct S { ~S() { printf(\"dtor\\n\"); } }; S a;` prints nothing at exit: the init function constructs globals, but nothing registers their destructors (g++: __cxa_atexit after each construction, so they run in reverse order at exit). An std::ofstream global never flushes; a global's cleanup side effects are lost."
---

```cpp
extern "C" int printf(const char*, ...);
struct S { char c; S(char x) : c(x) {} ~S() { printf("dtor %c\n", c); } };
S a('a');
int main() { printf("main\n"); }
```

g++: `main`, `dtor a`. pxx (ef8c1f48cb): `main` only. cxx_emit.inc has no
`__cxa_atexit` anywhere. Function-local statics too:
`static S& get() { static S l('l'); return l; }` never prints `dtor l`
(g++ registers on first construction, after the guard).

Fix direction: after each dynamic initialization of a global whose class
(or array element class) has a non-trivial destructor, register it with
`__cxa_atexit(dtor-thunk, &obj, &__dso_handle)`, as g++ does; the order then
falls out (reverse of construction).

## Fixed 2026-12-12

CxgStaticDtor (cxx_emit.inc) writes a file-scope thunk `cxsdtorN` calling
the destructor (CxgDtorCall, or CxgArrDtor for an array of classes) and
returns `__pxx_atexit(cxsdtorN);`, placed right after the object's
construction: in a global's dynamic-initialization block, after its
default construction, or alone for a constant-initialized one; for a
block-scope static inside its guard, the thunk reads the object through a
file-scope pointer `cxsdtorNp` set there. The pxx runtime's table
(lib/rtl/pxxcio.pas) is drained LIFO when main returns, so the order is the
reverse of construction, as g++'s __cxa_atexit gives.

Not glibc's atexit: libc.so has none, and pxx's exit path never runs
glibc's __cxa_atexit list. An explicit exit() is still glibc's and skips the
table: bug-cxx17-atexit-and-exit-handlers-in-a-cxx-program.

Test: cpp17/static_storage_destructors_run_at_exit (globals, an aggregate,
arrays, a default-constructed std::map, block-scope statics, one never
constructed).
