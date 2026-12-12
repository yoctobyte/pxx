---
title: "C++17: destructors of objects with static storage duration never run"
status: open
owner: claude-pxx
area: cxx17-frontend
created: 2026-12-12
summary: "`struct S { ~S() { printf(\"dtor\\n\"); } }; S a;` prints nothing at exit: the init function constructs globals, but nothing registers their destructors (g++: __cxa_atexit after each construction, so they run in reverse order at exit). An std::ofstream global never flushes; a global's cleanup side effects are lost."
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
