// An out-of-line conversion function of a class template,
// `template <...> inline poly_int<N, C>::operator C () const` (gcc
// poly-int.h): the qualified name ending in ::operator was read as a type,
// `typename poly_int<...>::operator`, declaring a function C, and the class's
// conversion function was never defined (undefined at link).
#include <stdio.h>
template <unsigned N, typename C> struct poly_int { C coeffs[N]; operator C () const; template <typename T> poly_int &operator+= (const T &v) { coeffs[0] += v; return *this; } };
template <unsigned N, typename C> inline poly_int<N, C>::operator C () const { return coeffs[0]; }
typedef poly_int<1, long> poly_int64;
static long use (poly_int64 p) { long x = p; return x + (long) p; }
int main () { poly_int64 a; a.coeffs[0] = 20; a += 1; printf ("%ld\n", use (a)); return 0; }
