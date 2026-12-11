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
#include <stdio.h>
#include <string>
namespace mz {
template <unsigned N, typename C> struct poly_int { C c[N]; };
template <unsigned N, typename C> int dump_dec (const poly_int<N, C> &p) { return (int) p.c[0]; }
template int dump_dec<1u, long> (const poly_int<1u, long> &);
template <typename Type, Type Empty, Type Deleted = Empty> struct int_hash { Type e = Empty, d = Deleted; };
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
}
int main () {
  using namespace mz;
  poly_int<1u, long> p { { 5 } };
  int_hash<unsigned, 4294967295u> h;
  dint a { 3 }, b { 1 };
  acc c;
  int arr[3];
  printf ("%d %d %d %d %d %d %s %s %d\n", len ("abcd"), cnt (arr), dump_dec (p), live (&h), (-a).v, (a - b).v,
          c.as_string (3).c_str (), labelp->c_str (), (int) (same (&label) == fresh (0)));
  return 0;
}
