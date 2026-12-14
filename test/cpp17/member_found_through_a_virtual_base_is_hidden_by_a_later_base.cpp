// Name lookup: with virtual F, X : C, B and B declaring P (plus using F::P),
// X's P is B's set: it dominates the F::P reached first through C
// ([class.member.lookup]). pxx took the first one found, and cmake's
// PopulateInterfaceProperties (a virtual-diamond of export generators) had
// no viable function.
#include <stdio.h>
struct F { virtual ~F () {} int P (int a, int b, int c) { return a + b + c; } };
struct C : virtual F { };
struct B : virtual F { using F::P; int P (int a) { return a * 100; } };
struct X : C, B { int run () { return P (1, 2, 3); } };
struct Y : C, B { int run () { return this->B::P (2); } };
int main () { B b; printf ("%d\n", b.P (1, 2, 3)); fflush (stdout); X x; printf ("%d\n", x.F::P (1, 1, 1)); fflush (stdout); Y y; printf ("%d\n", y.run ()); fflush (stdout); printf ("%d\n", x.run ()); }
