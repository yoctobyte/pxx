// a static object nothing names still runs its constructor and destructor
#include <cstdio>
static struct A { A () { printf ("A\n"); } } a;
struct B { B () { printf ("B\n"); } } b;
struct C { C () { printf ("C\n"); } }; static C c;
static struct D { int x; D () : x (4) { printf ("D\n"); } ~D () { printf ("~D\n"); } } d1, d2;
int main () { printf ("main %d\n", d2.x); static struct E { E () { printf ("E\n"); } } e; struct F { F () { printf ("F\n"); } } f; }
