// static_cast<A &> (w) of a class to a reference of a non-class type goes
// through the class's conversion function: the object itself was
// reinterpreted as the array (fmt's unwrap (std::cref (str)), args-test).
#include <cstdio>
using A = const char[11];
struct C { int i; };
struct RC { const C *p; operator const C &() const { return *p; } };
struct B { int b; };
struct D : B { int d; operator const B &() const { static B o {99}; return o; } };
struct W { A *d; A &get () const { return *d; } operator A &() const { return get (); } operator A &() { return *d; } };
A &id (A &r) { return r; }
int main () {
  char str[] = "1234567890";
  const W w {&str};
  W m {&str};
  A &a = w.get ();
  A &b = w;
  A &c = id (str);
  A &d = static_cast<A &> (w);
  A &e = m;
  C cc {3};
  RC rc {&cc};
  const C &rcr = static_cast<const C &> (rc);
  D dd;
  dd.b = 5;
  std::printf ("%d %d %d ", (int) (&rcr == &cc), static_cast<const B &> (dd).b, static_cast<const C &> (rc).i);
  std::printf ("%d %d %d %d %d\n", (int) ((const void *) a == str), (int) ((const void *) b == str), (int) ((const void *) c == str), (int) ((const void *) d == str), (int) ((const void *) e == str));
}
