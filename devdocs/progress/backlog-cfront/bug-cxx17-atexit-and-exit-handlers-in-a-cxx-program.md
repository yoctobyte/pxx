---
title: "C++17: a C++ program's atexit() is an undefined symbol, and exit() skips pxx's handlers"
status: open
owner: unassigned
area: cxx17-frontend
created: 2026-12-12
summary: "A C++ program imports libc from the system; `atexit(f)` fails at run time with `symbol lookup error: undefined symbol: atexit` (glibc keeps atexit in libc_nonshared.a, not libc.so). glibc's __cxa_atexit handlers never run either (pxx's exit path is fflush + its own table). An explicit exit() is glibc's, which does not drain pxx's __pxx_atexit table (static destructors since this ticket's sibling)."
---

```cpp
#include <cstdlib>
#include <cstdio>
static void bye() { printf("bye\n"); }
int main() { atexit(bye); printf("main\n"); }
```

pxx (cbc565861c): `main`, then `./a: symbol lookup error: ./a: undefined
symbol: atexit`; the warning lists atexit among the names "crtl does not
define".

Related: static-storage destructors register with `__pxx_atexit` (the
table the entry stub drains when main returns), see
done/bug-cxx17-destructors-of-static-storage-objects-never-run. They do
not run when the program ends with an explicit `exit()` (glibc's), and a
handler registered through glibc's `__cxa_atexit` (libstdc++.so's own
statics) is never run.

Fix direction: in a C++ program, route atexit / __cxa_atexit / exit to the
pxx runtime (as --system-libs routes atexit to __cxa_atexit), so one table
serves all three and an explicit exit() drains it.
