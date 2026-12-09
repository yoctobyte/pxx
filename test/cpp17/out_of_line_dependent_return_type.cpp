// An out-of-line member template whose return type is a dependent
// typename (`typename if_lossless<T, C, bool>::type`, gcc poly_int::
// is_constant (T *)) matches its in-class declaration; it was left
// undefined ("is_constant has no definition to instantiate").
#include <stdio.h>
template <class A, class B> struct pt { static const bool lossless_p = sizeof(A) >= sizeof(B); };
template <class T1, class T2, class T3, bool lp = pt<T1, T2>::lossless_p> struct if_lossless;
template <class T1, class T2, class T3> struct if_lossless<T1, T2, T3, true> { typedef T3 type; };
template <unsigned N, class C> struct pi { C coeffs[N]; bool is_constant() const; template <class T> typename if_lossless<T, C, bool>::type is_constant(T *v) const; };
template <unsigned N, class C> inline bool pi<N, C>::is_constant() const { for (unsigned i = 1; i < N; i++) if (coeffs[i] != 0) return false; return true; }
template <unsigned N, class C> template <class T> inline typename if_lossless<T, C, bool>::type pi<N, C>::is_constant(T *v) const { if (is_constant()) { *v = coeffs[0]; return true; } return false; }
int main() { pi<2, long> a = {{5, 0}}; long v = 0; bool b = a.is_constant(&v); printf("%d %ld\n", (int)b, v); }
