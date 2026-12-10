// equal to g++: a variable template partial specialization on void_t
// (std::variant's __accepted_index<_Tp, _Variant, void_t<_FUN_type<...>>>)
#include <type_traits>
#include <stdio.h>
template <class T> struct has { typedef int tag; static const int value = 7; };
template <class T> using tag_t = typename T::tag;
template <class T, class = void> constexpr int idx = -1;
template <class T> constexpr int idx <T, std::void_t <tag_t <T> > > = T::value;
template <class T, class = void> struct S { static const int v = -1; };
template <class T> struct S <T, std::void_t <tag_t <T> > > { static const int v = T::value; };
int main () { printf ("%d %d %d %d\n", idx <has <int> >, idx <int>, S <has <int> >::v, S <int>::v); return 0; }
