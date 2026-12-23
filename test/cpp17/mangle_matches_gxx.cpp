// equal to g++: the names pxx defines for these must be g++'s, so pxx and
// g++ objects of gcc link together. The row compares the defined symbols
// mentioning mz (nm) of `pxx -c` and `g++ -c`, then runs it as usual.
// A non-type template parameter as an argument is X T_ E (pp_wide_integer's
// poly_int<N, C>); a defaulted value argument has the parameter's type as
// substituted (int_hash<unsigned, 4294967295u>: Lj, not LT_); a unary
// operator- is ng; a function returning std::string carries the cxx11 tag
// of std::__cxx11 (attr_access::array_as_string), unless a parameter type
// shows it already; so does a variable of such a type; an array bound that
// is a non-type template parameter is A T_ _ (const char (&)[I]: RAT__Kc).
// A constant expression argument is its value, typed by its parameter,
// also inside another template's arguments and when the parameter's type
// is a type parameter (gcc's call_summary: hash_map<int_hash <int, 0, -1>,
// T>, Lin1E, not X ngLi1E E).
#include <stdio.h>
#include <string>
#include <type_traits>
namespace mz {
template <unsigned N, typename C> struct poly_int { C c[N]; };
template <unsigned N, typename C> int dump_dec (const poly_int<N, C> &p) { return (int) p.c[0]; }
template int dump_dec<1u, long> (const poly_int<1u, long> &);
template <typename Type, Type Empty, Type Deleted = Empty> struct int_hash { Type e = Empty, d = Deleted; static bool is_deleted (Type v) { return v == Deleted; } };
int live (int_hash<unsigned, 4294967295u> *h) { return h->d == 4294967295u; }
struct dint { int v; dint operator- () const; dint operator- (dint o) const; };
dint dint::operator- () const { return dint { -v }; }
dint dint::operator- (dint o) const { return dint { v - o.v }; }
struct acc { std::string as_string (int) const; };
std::string acc::as_string (int n) const { return std::string (n, 'x'); }
std::string label = "tag";
std::string *labelp = &label;
std::string *same (std::string *s) { return s; }
std::string *fresh (int) { return &label; }
template <int I> int len (const char (&)[I]) { return I; }
template <unsigned long N, typename T> int cnt (T (&)[N]) { return (int) N; }
template int len<5> (const char (&)[5]);
template int cnt<3ul, int> (int (&)[3]);
template <typename H, typename V> struct hash_map {
  V vals[2]; int keys[2];
  V *get (int k) { for (int i = 0; i < 2; i++) if (!H::is_deleted (keys[i]) && keys[i] == k) return &vals[i]; return 0; }
};
template <typename T> struct call_summary {
  typedef int_hash <int, 0, -1> map_hash;
  hash_map<map_hash, T> m_map;
  T get (int uid) { T *v = m_map.get (uid); return v == 0 ? 0 : *v; }
};
int summ (call_summary<int *> *s, hash_map<int_hash <unsigned, 2 * 3 - 5>, char> *u) { return (s->get (3) != 0) + (u->get (1) != 0); }
// a member typedef whose value argument is an expression of T, named
// through an instance: mval<bool, true>, not mval<bool, sizeof (T) == 4>
template <typename T, T v> struct mval { };
template <typename T> struct mvhold { typedef mval<bool, sizeof (T) == 4> L; };
int mvtake (mvhold<int>::L) { return 0; }
// a class template instance's member templates: the class's parameter is
// its argument, only their own stay T_ (put was _ZN2mz2OmIcE3putIiEEiT_S3_,
// which overload put2 (V, V) would have shared)
template <typename C> struct Om {
  template <typename V> int put (V, C) { return 1; }
  template <typename V> static C *get (V *, const Om<C> &, C) { return 0; }
  template <typename V> auto dt (V v, C c) -> decltype (v + c) { return v + c; }
};
int omuse () { Om<char> o; int k = 0; return o.put (5, 'c') + (o.get (&k, o, 'c') == 0) + (int) o.dt (2.0, '\2'); }
// _Complex T is C <T>, substitutable: it was `i`, and an overload on
// _Complex double and on _Complex float was one function
int cx1 (_Complex double) { return 1; }
int cx2 (_Complex float, _Complex float) { return 2; }
int cx3 (_Complex double *, const _Complex double &) { return 3; }
// a defaulted value argument whose parameter's type depends on an earlier
// parameter through an alias (cmake's enum_set<Enum, enable_if_t<...,
// int> = 0>): typed by that type substituted, Li0E, not the type as written
enum class vt : unsigned { a, b };
template <typename E, typename std::enable_if_t<std::is_enum<E>::value, int> = 0>
struct eset { int v; };
int eset_use (const eset<vt> &s) { return s.v; }
}
int main () {
  using namespace mz;
  poly_int<1u, long> p { { 5 } };
  int_hash<unsigned, 4294967295u> h;
  dint a { 3 }, b { 1 };
  acc c;
  int arr[3];
  call_summary<int *> cs {}; hash_map<int_hash <unsigned, 2 * 3 - 5>, char> hu {};
  int x = 7; cs.m_map.keys[0] = 3; cs.m_map.vals[0] = &x; hu.keys[0] = -1u; hu.keys[1] = 9;
  printf ("%d ", omuse ());
  printf ("%d ", eset_use (eset<vt> { 4 }));
  printf ("%d %d %d %d %d %d %s %s %d\n", len ("abcd"), cnt (arr), dump_dec (p), live (&h), (-a).v, (a - b).v,
          c.as_string (3).c_str (), labelp->c_str (), (int) (same (&label) == fresh (0)) + 10 * summ (&cs, &hu));
  return 0;
}
