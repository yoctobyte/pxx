/* __builtin_nextafterf (std::nextafter (float, float), llvm
   BalancedPartitioning.cpp) was an undeclared function. It steps to the
   next float, which is not the next double: crtl gains nextafterf. */
int main(void) {
  int r = 0;
  float one = 1.0f, up = __builtin_nextafterf(one, 2.0f), dn = __builtin_nextafterf(one, 0.0f);
  float z = __builtin_nextafterf(0.0f, -1.0f);
  if (up > one && up - one == 1.0f / 8388608.0f) r += 1;        /* 2^-23 */
  if (dn < one && one - dn == 1.0f / 16777216.0f) r += 2;       /* 2^-24 */
  if (z < 0.0f && z > -1e-44f) r += 4;                          /* -min subnormal */
  if (__builtin_nextafterf(3.0f, 3.0f) == 3.0f) r += 8;
  if (__builtin_nextafterf(-1.0f, -2.0f) < -1.0f) r += 16;
  return r + 20;   /* 31 + 20 = 51 */
}
