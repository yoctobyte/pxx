/* libstdc++'s std::lround (float) is __builtin_lroundf, which the C stage
   did not know (cmake cmCTestTestHandler.cxx "call to undeclared function:
   __builtin_lroundf"). The float forms call the double ones (a float widens
   to double exactly); lround rounds half away from zero, lrint by the
   current rounding mode (to nearest even). */
int main(void) {
  int r = 0;
  if (__builtin_lroundf(2.5f) == 3) r += 1;
  if (__builtin_lroundf(-2.5f) == -3) r += 2;
  if (__builtin_lround(7.5) == 8) r += 4;
  if (__builtin_llround(-1.5) == -2) r += 8;
  if (__builtin_llroundf(4.4f) == 4) r += 16;
  if (__builtin_lrint(2.5) == 2) r += 32;
  if (__builtin_lrintf(3.5f) == 4) r += 64;
  return r - 70;   /* 127 - 70 = 57 */
}
