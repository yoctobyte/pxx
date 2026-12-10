// equal to g++: using-declarations of one name from several bases all stay
// (the second used to hide the first), also through template-id bases
#include <stdio.h>
struct B0 { static int f (int) { return 0; } };
struct B1 { static int f (double) { return 1; } };
struct A : B0, B1 { using B0::f; using B1::f; };
struct C : B0, B1 { using B0::f; using B1::f; int g () { return f (2.5) * 10 + f (3); } };
struct M0 { int f (int) { return 0; } };
struct M1 { int f (double) { return 1; } };
struct N : M0, M1 { using M0::f; using M1::f; };
int main () { C c; N n; printf ("%d %d %d %d %d\n", A::f (2.5), A::f (3), c.g (), n.f (2.5), n.f (3)); return 0; }
