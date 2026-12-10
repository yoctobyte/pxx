// equal to g++: an explicit specialization written without its defaulted
// arguments (template <> struct pr <double>) matches a lookup that arrives
// completed under deduction (libstdc++ std::pow's __promote_2<int, long>)
#include <stdio.h>
#include <type_traits>
template <typename T, bool = std::is_integral <T>::value> struct pr { typedef double t; };
template <typename T> struct pr <T, false> { };
template <> struct pr <float> { typedef float t; };
template <> struct pr <double> { typedef double t; };
template <typename... T> using pt = decltype ((typename pr <T>::t (0) + ...));
template <typename T, typename U> using p2 = pr <pt <T, U> >;
template <typename T> typename pr <T>::t f1 (T) { return 1; }
template <typename T, typename U> typename pr <pt <T, U> >::t f2 (T, U) { return 2; }
template <typename T, typename U> typename p2 <T, U>::t f3 (T, U) { return 3; }
template <typename T, typename U> pt <T, U> f4 (T, U) { return 4; }
int main () { pr <long>::t a = 5; p2 <int, long>::t b = 6;
  printf ("%g %g %g %g %g %g\n", a, b, (double) f1 (3L), (double) f2 (1, 2L), (double) f3 (1, 2L), (double) f4 (1, 2L)); return 0; }
