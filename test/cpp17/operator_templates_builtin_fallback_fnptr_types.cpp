// equal to g++: (1) a member operator template is a candidate in operator
// syntax (gcc wide-int.h generic_wide_int's template<T> operator=, value-range
// `m_min = wi::one (p)`); (2) with no operator function viable, a class
// operand that converts to a scalar takes the built-in operator (gcc
// scalar_int_mode `iv->mode != iv->extend_mode`); (3) a function argument
// for a pointer-to-function template parameter must have its exact type, so
// hash_map's two traverse<Arg, f> are not ambiguous (gcc ipa-icf.cc)
#include <stdio.h>
#include <stddef.h>
struct hwp { long v; unsigned p; };
namespace wi { inline hwp one (unsigned p) { hwp h; h.v = 1; h.p = p; return h; } }
class wis {
public:
  long val; unsigned prec;
  wis () : val (0), prec (0) { }
  wis &operator = (const wis &o) { val = o.val; prec = o.prec; return *this; }
  template <typename T> wis &operator = (const T &x) { val = x.v + 100; prec = x.p; return *this; }
};
template <typename storage>
class gwi : public storage {
public:
  gwi () { }
  template <typename T> gwi &operator = (const T &);
};
template <typename storage>
template <typename T>
inline gwi <storage> &gwi <storage>::operator = (const T &x) { storage::operator = (x); return *this; }
typedef gwi <wis> wide_int;
struct prange { wide_int m_min; void set (unsigned p) { m_min = wi::one (p); } };
static void t1 () { prange r; r.set (8); wide_int a, b; a.val = 3; b = a; printf ("%ld %u %ld\n", r.m_min.val, r.m_min.prec, b.val); }
template <typename T> struct tr { };
template <> struct tr<long> { typedef bool result; };
template <typename T1, typename T2>
inline typename tr<T1>::result operator == (const T1 &x, const T2 &y) { return true; }
template <typename T1, typename T2>
inline typename tr<T1>::result operator != (const T1 &x, const T2 &y) { return true; }
enum rtx_code { PLUS, ROTATE };
enum machine_mode { E_QI, E_SI };
struct rtx_def { rtx_code code : 16; };
struct scalar_int_mode { machine_mode m; operator machine_mode () const { return m; } };
struct ivs { scalar_int_mode mode, extend_mode; };
static void t2 () {
  rtx_def x; x.code = ROTATE; ivs v; v.mode.m = E_QI; v.extend_mode.m = E_SI;
  printf ("%d %d %d\n", x.code == ROTATE, v.mode != v.extend_mode, 3L == 4);
}
template <typename K, typename Value>
struct hmap {
  K key; Value val;
  template<typename Arg, bool (*f)(const K &, const Value &, Arg)>
  int traverse (Arg a) const { return f (key, val, a) ? 1 : 2; }
  template<typename Arg, bool (*f)(const K &, Value *, Arg)>
  int traverse (Arg a) const { return f (key, (Value *) &val, a) ? 3 : 4; }
};
struct opt {
  static bool rel (int *const &k, long const &v, int *a) { return v == 5; }
  static bool relp (int *const &k, long *v, int *a) { return *v == 5; }
};
static void t3 () {
  hmap<int *, long> m; m.key = 0; m.val = 5;
  printf ("%d %d\n", m.traverse<int *, opt::rel> (NULL), m.traverse<int *, opt::relp> (NULL));
}
int main () { t1 (); t2 (); t3 (); }
