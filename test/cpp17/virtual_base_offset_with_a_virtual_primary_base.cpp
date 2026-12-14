// A virtual base offset read from a vtable whose class has a virtual primary
// base (a virtual base holding only its vptr): its vcall offsets sit among
// the vbase offsets. pxx read slot 0, the first virtual function, as the
// offset, and constructing the diamond crashed.
#include <stdio.h>
struct F { virtual ~F () {} virtual int f () { return 1; } };
struct G { virtual ~G () {} int g = 50; virtual int h () { return g; } };
struct C : virtual F { int c = 3; int f () override { return 10 + c; } };
struct B : virtual F, virtual G { int b = 4; int h () override { return 100 + b; } };
struct D : virtual G { int d = 5; };
struct X : C, B, D { int x = 6; int f () override { return 1000 + x; } };
struct Y : B, C { };
static int viaF (F *p) { return p->f (); }
static int viaG (G *p) { return p->h () + p->g; }
static int viaB (B *p) { return p->b + viaF (p) + viaG (p); }
static int viaC (C *p) { return p->c + viaF (p); }
static int viaD (D *p) { return p->d + viaG (p); }
int main () {
  X x; Y y; B b; C c; D d;
  printf ("%d %d %d %d %d\n", viaF (&x), viaG (&x), viaB (&x), viaC (&x), viaD (&x));
  printf ("%d %d %d %d\n", viaF (&y), viaG (&y), viaB (&y), viaC (&y));
  printf ("%d %d %d %d\n", viaB (&b), viaC (&c), viaD (&d), (int) sizeof (X) / 8);
  F *pf = new X; delete pf; G *pg = new Y; printf ("%d\n", pg->h ()); delete pg;
  return 0;
}
