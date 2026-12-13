/* gcc's __builtin_fabs / fabsf / fabsl mean the library functions; they
   were "call to undeclared function" (llvm FileUtilities.cpp, through
   libstdc++'s std::abs (double) in bits/std_abs.h). rc 42. */
int main(void) {
  double d = __builtin_fabs(-20.5);
  float f = __builtin_fabsf(-20.5f);
  long double l = __builtin_fabsl(-1.0L);
  return (int)(d + f + (double)l);
}
