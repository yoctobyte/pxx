// A class used only through pointers still has its size: pointer
// arithmetic, ++/--, +=/-=, a subscript and a difference
// stride by the whole class. pxx only forward-declared such a class in the
// C it emits, and the C stage stepped over the incomplete type one byte at
// a time (gcc's vec<ipa_jump_func>::operator[] in ipa-icf-gimple.cc: jf =
// data + i bytes, cc1 -O2 crashed in ipa_vr::known_p on cp-demangle.c).
#include <cstdio>

struct elem { long a[8]; };

template <typename T> struct vec
{
  unsigned n;
  T *address () { return (T *) (this + 1); }
  T &operator[] (unsigned i) { return address ()[i]; }
};

static long buf[128];

static long stride_index (vec<elem> *v) { return (char *) &(*v)[3] - (char *) &(*v)[0]; }
static long stride_plus (elem *p) { return (char *) (p + 2) - (char *) p; }
static long stride_minus (elem *p) { return (char *) p - (char *) (p - 1); }
static long stride_inc (elem *p) { elem *q = p; q++; ++q; return (char *) q - (char *) p; }
static long stride_dec (elem *p) { elem *q = p; q--; return (char *) p - (char *) q; }
static long stride_add_assign (elem *p) { elem *q = p; q += 3; q -= 1; return (char *) q - (char *) p; }
static long difference (elem *p) { return (p + 5) - p; }

int main ()
{
  vec<elem> *v = (vec<elem> *) buf;
  elem *p = v->address () + 2;
  long hdr = (long) ((char *) v->address () - (char *) v);
  std::printf ("%ld %ld %ld %ld %ld %ld %ld %ld\n", stride_index (v), stride_plus (p), stride_minus (p),
               stride_inc (p), stride_dec (p), stride_add_assign (p), difference (p), hdr);
  return 0;
}
