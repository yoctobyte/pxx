// equal to g++: names a pxx object and a g++ object of gcc must agree on
// (each is referenced below by its g++ name, so a wrong one does not link):
// a non-type template parameter as an argument is X T_ E (pp_wide_integer's
// poly_int<N, C>); a defaulted value argument has the parameter's type as
// substituted (int_hash<unsigned, 4294967295u>: Lj, not LT_); a unary
// operator- is ng; a function returning std::string carries the cxx11 tag
// of std::__cxx11 (attr_access::array_as_string); an array bound that is a
// non-type template parameter is A T_ _ (const char (&)[I]: RAT__Kc).
#include <stdio.h>
#include <string>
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
template <int I> int len (const char (&)[I]) { return I; }
template <unsigned long N, typename T> int cnt (T (&)[N]) { return (int) N; }
namespace nsv { std::string label = "tag"; }
extern "C" char _Z8dump_decILj1ElEiRK8poly_intIXT_ET0_E[];
extern "C" char _Z4liveP8int_hashIjLj4294967295ELj4294967295EE[];
extern "C" char _ZNK4dintngEv[];
extern "C" char _ZNK4dintmiES_[];
extern "C" char _ZNK3acc9as_stringB5cxx11Ei[];
extern "C" char _ZN3nsv5labelB5cxx11E[];
extern "C" char _Z3lenILi5EEiRAT__Kc[];
extern "C" char _Z3cntILm3EiEiRAT__T0_[];
int main () {
  poly_int<1u, long> p { { 5 } };
  int_hash<unsigned, 4294967295u> h;
  dint a { 3 }, b { 1 };
  acc c;
  int arr[3];
  int linked = (_Z8dump_decILj1ElEiRK8poly_intIXT_ET0_E != 0) + (_Z4liveP8int_hashIjLj4294967295ELj4294967295EE != 0)
    + (_ZNK4dintngEv != 0) + (_ZNK4dintmiES_ != 0) + (_ZNK3acc9as_stringB5cxx11Ei != 0) + (_ZN3nsv5labelB5cxx11E != 0)
    + (_Z3lenILi5EEiRAT__Kc != 0) + (_Z3cntILm3EiEiRAT__T0_ != 0);
  printf ("%d %d %d %d %d %d %s %s %d\n", len ("abcd"), cnt (arr), dump_dec (p), live (&h), (-a).v, (a - b).v, c.as_string (3).c_str (), nsv::label.c_str (), linked);
  return 0;
}
