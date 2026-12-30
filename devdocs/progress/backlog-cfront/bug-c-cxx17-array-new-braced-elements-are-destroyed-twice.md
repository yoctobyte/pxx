---
slug: bug-c-cxx17-array-new-braced-elements-are-destroyed-twice
title: "C++17: `new D[2] {{4}, {5}}` copies each element from a temporary and destroys the temporary: every destructor runs twice"
track: C
prio: 30
type: bug
status: backlog
owner: ""
created: 2026-12-30
found-by: claude-cxx
summary: "Aggregate elements of a braced array new (class with a destructor) are built in a temporary, copied in, and the temporary is destroyed at the end of the full expression: ~D runs at the new and again at delete[]. g++ builds them in place. Silent; in v457. A class with a constructor taking the value (`new C[2]{6, 7}`) is right."
---

# Repro

    extern "C" int printf(const char *, ...);
    struct D { int a = 1; ~D() { printf("~D %d\n", a); } };
    int main() { D *d = new D[2]{{4}, {5}}; printf("mid\n"); delete[] d; }

g++: `mid ~D 5 ~D 4`. pxx: `~D 5 ~D 4 mid ~D 5 ~D 4`.

# Where

CxgNewExpr, the braced-list branch (compiler/cxx_emit.inc): each element is
a cnkConstruct, the trivial copy of a cnkTemp around the cnkInitList, so it
goes to CxgConstructInto and emits
`*(t1 + 0) = *(t2 = (struct cx1D){.a = 4}, &t2)` plus `_ZN1DD1Ev(&t2)` after
the statement. Copy elision ([dcl.init]/17.6.1, a prvalue of the same class)
should build the list at `t1 + 0` (CxgListInto / CxgInitAt) with no
temporary. Changing CxgInitAt alone does not reach it: the element is not
passed there. Check declarations (`D a[2] = {{4}, {5}};`, `D x = D{4};`)
for the same copy while there.

# Done when

The repro matches g++, with a cpp17 test in the cxx17 row.
