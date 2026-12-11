// A union's destructor destroys none of its members, even when a member
// has a non-trivial destructor: the program destroys the active member
// itself. pxx's destructor epilogue destroyed every member, so gcc's
// value_range (a union buffer_type with an empty ~buffer_type ()) freed
// the heap storage of an inactive wide_int: double free in pxx-built cc1.
// Variant members of an anonymous union in a class are not destroyed either.
#include <cstdio>
#include <new>

static int dtors = 0;

struct A { int tag; A () : tag (1) { } ~A () { dtors += 1; } };
struct B { int tag; B () : tag (2) { } ~B () { dtors += 10; } };

union U
{
  A a;
  B b;
  U () { }
  ~U () { }
};

struct holder
{
  bool is_b;
  U u;
  holder (bool b) : is_b (b) { if (b) new (&u.b) B (); else new (&u.a) A (); }
  ~holder () { if (is_b) u.b.~B (); else u.a.~A (); }
};

struct anon
{
  int kind;
  union { A x; B y; };
  anon () : kind (0) { new (&x) A (); }
  ~anon () { x.~A (); }
};

int main ()
{
  { holder h (false); }
  int a = dtors; dtors = 0;
  { holder h (true); }
  int b = dtors; dtors = 0;
  { anon n; }
  int c = dtors; dtors = 0;
  { U u; }
  std::printf ("%d %d %d %d\n", a, b, c, dtors);
  return 0;
}
