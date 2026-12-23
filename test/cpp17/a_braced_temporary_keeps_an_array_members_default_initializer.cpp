// B{} with `int a[3] = {1, 2, 3}`: the default initializer was emitted as
// `.a = ((int [3]){1, 2, 3})`, which the C stage read as 0 (fmt ranges-test
// lvalue_qualified_begin_end printed garbage)
#include <cstdio>
struct A { int x = 5; };
struct B { int a[3] = {1, 2, 3}; };
struct C { int a[3] = {1, 2, 3}; int f () & { return a[1]; } };
struct D { int a[3] = {1, 2, 3}; int f () { return a[1]; } };
int main () { B b; B b2{}; std::printf ("%d %d %d %d %d %d %d\n", A{}.x, B{}.a[1], b.a[1], b2.a[1], C{}.a[1], D{}.f (), D{}.a[2]); }
