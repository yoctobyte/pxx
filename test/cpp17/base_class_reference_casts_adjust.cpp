// Casts between a class and a base not at offset 0: static_cast<B &> (d),
// (B &) d, static_cast<D &> (b), static_cast<D *> (pb) and (D &) b named the
// wrong bytes (a silent miscompile; only the implicit conversions and the
// derived-to-base pointer cast adjusted).
#include <stdio.h>
struct A { int a = 1; }; struct B { int h = 7; };
struct D : A, B { };
int g(B &b) { return b.h; }
struct E : A, B { int z = 9; };
int main() { D d; B &r = d; B *p = &d; E e; B &b = e; B *pb = &e; B *pn = nullptr;
  printf("%d %d %d %d %d %d %d\n", r.h, p->h, g(d), static_cast<B &>(d).h, ((B &)d).h, static_cast<E &>(b).z + static_cast<E *>(pb)->z, (int)(static_cast<E *>(pn) == nullptr)); }
