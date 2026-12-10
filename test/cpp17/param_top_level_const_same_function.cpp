// Top-level const on a by-value parameter is not part of the function type
// ([dcl.fct]/5): a declaration `f (const S)` and a definition `f (S)` are one
// function. They were two overloads, so a call was ambiguous (gcc prime-paths
// trie::insert (const array_slice<const int>)).
#include <stdio.h>
struct S { int v; };
struct T { int f (const S s); int f (const int *p); int g (const int x) const; };
int T::f (S s) { s.v++; return s.v; }
int T::f (const int *p) { return *p; }
int T::g (int x) const { x++; return x; }
int h (const int a); int h (int a) { return a * 2; }
int main () { T t; S s {4}; int k = 9; printf ("%d %d %d %d\n", t.f (s), t.f (&k), t.g (1), h (3)); }
