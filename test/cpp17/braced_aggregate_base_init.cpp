// equal to g++: a braced mem-initializer of an aggregate base is
// list-initialization of its members (atomic_flag's
// `__atomic_flag_base{ _S_init(__i) }`), beside a base with a constructor
#include <stdio.h>
struct B { unsigned char i; };
struct C { int a; C (int x) : a (x * 2) {} };
struct E { int p, q; };
struct D : public B, public C, public E { D (bool v) : B{ v ? (unsigned char) 7 : (unsigned char) 2 }, C{ 4 }, E{ 1, 2 } { } };
struct M { B b; M () : b{ 5 } { } };
int main () { D d (true); M m; printf ("%d %d %d %d %d\n", d.i, d.a, d.p, d.q, m.b.i); return 0; }
