// Each return shape of gcc's tree_nonzero_bits (fold-const.cc), on a type
// that owns heap storage like a wide wide_int: every object is destroyed
// exactly once. pxx-built cc1 freed one wide_int twice there.
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int live = 0, bad = 0;

struct W
{
  long *p;
  W (long v) : p ((long *) std::malloc (16)) { *p = v; live++; }
  W (const W &o) : p ((long *) std::malloc (16)) { *p = *o.p; live++; }
  W &operator= (const W &o) { *p = *o.p; return *this; }
  ~W () { if (!p) bad++; else { *p = -999; std::free (p); p = 0; } live--; }
  static W from (const W &x, int bits) { return W (*x.p & ((1L << bits) - 1)); }
};

template <typename A, typename B> static W bit_and (const A &a, const B &b) { return W (*a.p & *b.p); }
template <typename A, typename B> static W bit_or (const A &a, const B &b) { return W (*a.p | *b.p); }
template <typename A> static bool neg_p (const A &a) { return *a.p < 0; }
static W lshift (const W &a, const W &n) { return W (*a.p << *n.p); }
static W rshift (const W &a, const W &n) { return W (*a.p >> *n.p); }
static W neg (const W &a) { return W (-*a.p); }

struct T { int code; long v; T *a, *b, *c; };

static W nz (const T *t)
{
  switch (t->code)
    {
    case 0: return W (t->v);
    case 1: return nz (t->a);
    case 2: return bit_and (nz (t->a), nz (t->b));
    case 3: return bit_or (nz (t->b), nz (t->c));
    case 4: return W::from (nz (t->a), 4);
    case 5:
      {
        W n1 = nz (t->a);
        W n2 = nz (t->b);
        if (*bit_and (n1, n2).p == 0)
          return bit_or (n1, n2);
      }
      break;
    case 6:
      {
        W n = nz (t->a);
        W s = W (t->v);
        return neg_p (s) ? rshift (n, neg (s)) : lshift (n, s);
      }
    default:
      break;
    }
  return W (-1);
}

int main ()
{
  T c3 = {0, 3}, c12 = {0, 12}, c5 = {0, 5}, cneg = {0, -1};
  T paren = {1, 0, &c12}, an = {2, 0, &c12, &c5}, orr = {3, 0, 0, &c3, &c12};
  T conv = {4, 0, &orr}, plus = {5, 0, &c3, &c12}, plus2 = {5, 0, &c3, &c5};
  T shl = {6, 2, &an}, shr = {6, -1, &c12}, dflt = {9};
  T *all[] = {&paren, &an, &orr, &conv, &plus, &plus2, &shl, &shr, &dflt};
  for (T *t : all)
    {
      W r = nz (t);
      std::printf ("%ld ", *r.p);
    }
  std::printf ("| live %d bad %d\n", live, bad);
  return 0;
}
