// two class lvalues of a base and a derived type: the conditional is an
// lvalue of the base ([expr.cond]/4.1), the derived operand's base
// subobject. cmake's `WriteBuild (cond ? os : *GetImplFileStream (c), b)`.
// An lvalue conditional is also an object to assign to or through.
extern "C" int printf (const char *, ...);
struct A { int a = 7; };
struct B { int k = 1; virtual ~B () {} };
struct D : A, B { int z = 2; };
int f (B &b, int c) { return b.k + c; }
int g (const B &b) { return b.k; }
int main (int argc, char **) {
  B b;
  D d;
  d.k = 10;
  D *pd = &d;
  int r1 = f (argc > 5 ? b : *pd, 0);
  int r2 = f (argc < 5 ? b : d, 1);
  int r3 = g (argc < 5 ? d : b);
  (argc < 5 ? d : b).k = 30;
  (argc > 5 ? d : b).k = 40;
  B &rb = argc < 5 ? *pd : b;
  B x, y;
  (argc < 5 ? x : y).k = 50;
  int i = 1, j = 2;
  (argc < 5 ? i : j) = 9;
  ++(argc > 5 ? i : j);
  printf ("%d %d %d %d %d %d %d\n", r1, r2, r3, d.k, b.k, rb.k, (int) (&rb == static_cast<B *> (pd)));
  printf ("%d %d %d %d\n", x.k, y.k, i, j);
  return 0;
}
