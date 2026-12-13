/* gcc's __builtin_ceil / ceilf / ceill and __builtin_floor / floorf /
   floorl are the library functions: libstdc++'s <cmath> std::ceil calls
   them (cmake cmQtAutoGenerator.cxx: "call to undeclared function:
   __builtin_ceil"). No <math.h> here, as in that unit's path. */
int main(void) {
  double a = __builtin_ceil(2.25);         /* 3 */
  float b = __builtin_ceilf(-1.5f);        /* -1 */
  long double c = __builtin_ceill(4.01L);  /* 5 */
  double d = __builtin_floor(2.75);        /* 2 */
  float e = __builtin_floorf(-1.5f);       /* -2 */
  long double f = __builtin_floorl(7.9L);  /* 7 */
  return (int)(a * 10 + b + c + d * 3 + e + f); /* 30 - 1 + 5 + 6 - 2 + 7 = 45 */
}
