---
slug: bug-c-cxx17-class-operator-new-array-and-delete-array-are-ignored
title: "C++17: a class's own operator new[] / operator delete[] are never called: `new T[n]` and `delete[] p` use the global ones"
track: C
prio: 30
type: bug
status: backlog
owner: ""
created: 2026-12-30
found-by: claude-cxx
summary: "`new A[3]` / `delete[] a` for a class with its own operator new[] and operator delete[] call _Znam / _ZdaPv: silent, and memory a class array allocator hands out (a pool) goes to free(). Found next to the sized operator delete fix (483192cefb), which covers single objects only. Same on v457. Not a gcc 15.2 blocker (the build passes without it)."
---

# Repro

    extern "C" int printf(const char *, ...);
    extern "C" void *malloc(unsigned long);
    extern "C" void free(void *);
    struct A {
      int a = 1;
      void *operator new[](unsigned long n) { printf("new[] %lu\n", n); return malloc(n); }
      void operator delete[](void *p) { printf("delete[]\n"); free(p); }
    };
    struct D {
      int a = 1; ~D() {}
      void *operator new[](unsigned long n) { printf("Dnew[] %lu\n", n); return malloc(n); }
      void operator delete[](void *p, unsigned long n) { printf("Ddelete[] %lu\n", n); free(p); }
    };
    int main() { A *a = new A[3]; delete[] a; D *d = new D[2]; delete[] d; return 0; }

g++: `new[] 12 delete[] Dnew[] 16 Ddelete[] 16`. pxx --cxx17 prints nothing.

# Where

compiler/cxx_emit.inc: every `_Znam(` in CxgNewExpr (about six sites, with and
without the 8-byte cookie) and the two `_ZdaPv(` in CxgDeleteExpr. Sema has
CxsClassOpNew / CxsClassOpDelete for the single-object forms; the array forms
need their twins (`operator new[]`, `operator delete[]`, the sized
`(void *, size_t)` one as the usual deallocation function when there is no
`(void *)` one).

# The cookie

The Itanium ABI puts the element count before the array when the element type
has a non-trivial destructor, AND when the usual deallocation function is a
sized `operator delete[] (void *, size_t)` ([expr.new], Itanium 2.7). The
sized call then gets the whole allocation size, cookie included (16 for two
4-byte D above). pxx's cookie rule today is the destructor one only.

# Done when

The repro matches g++, with a cpp17 test in the cxx17 row, both cookie cases
covered.
