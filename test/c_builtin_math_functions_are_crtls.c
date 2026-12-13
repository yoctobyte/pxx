/* gcc's __builtin_<f> for the math functions crtl's math.h declares
   (libstdc++'s <cmath>: std::log10 is __builtin_log10, llvm Signals.cpp
   "call to undeclared function: __builtin_log10"), and the long double
   forms math.h defines as the double one. No <math.h> here. */
int main(void) {
  int r = 0;
  r += (int)__builtin_log10(1000.0);               /* 3 */
  r += (int)__builtin_sqrt(49.0);                  /* 7 */
  r += (int)__builtin_pow(2.0, 5.0);               /* 32 */
  r += (int)__builtin_fmod(17.0, 5.0);             /* 2 */
  r += (int)__builtin_round(2.5);                  /* 3 */
  r += (int)__builtin_trunc(-3.7);                 /* -3 */
  r += (int)__builtin_hypot(3.0, 4.0);             /* 5 */
  r += (int)__builtin_sqrtf(16.0f);                /* 4 */
  r += (int)__builtin_log10l(100.0L);              /* 2 */
  r += (int)__builtin_ldexp(1.0, 4);               /* 16 */
  r += (int)(__builtin_fmax(1.5, -2.0) * 2);       /* 3 */
  return r;                                        /* 74 */
}
