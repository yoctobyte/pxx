/* SPDX-License-Identifier: Zlib */
/* A conditional or a comparison in a FLOAT constant initializer at file
   scope. The float folder had only + - * / and parentheses: a scalar took the
   condition's value (`double s1 = 1 ? 2.5 : 3.5` was 1), the rest of the
   initializer was skipped, and a float array element `1 ? 2.5 : 3.5` hung
   pxx (the integer folder stalled on the float arm). A leading minus also
   negated the whole expression: `-1.0 + 3.0` was -4. Values as gcc's.
   Exit code 42 when all match. */
double s1 = 1 ? 2.5 : 3.5;
double s2 = 2.5 > 1.0;
double s3 = (1 ? 2.5 : 3.5) * 2;
int i1 = (int) (0 ? 1.5 : 7.5);
double s4 = -1.0 + 3.0;
double s5 = sizeof (int) == 4 ? 0.25 : 0.5;
float s6 = 0.5 < 0.25 ? 1.0f : -2.0f;
double dd[4] = {1 ? 2.5 : 3.5, 1 == 1, -1.5 * 2, 0.5 >= 0.5};
float ff[3] = {0 ? 1.0f : (1 ? 2.0f : 3.0f), -0.5f, 2.5 != 2.5};
double plain[3] = {1.5, -2.5, 3};

int main (void)
{
  int bad = 0;
  if (s1 != 2.5) bad |= 1;
  if (s2 != 1.0) bad |= 2;
  if (s3 != 5.0) bad |= 4;
  if (i1 != 7) bad |= 8;
  if (s4 != 2.0) bad |= 16;
  if (s5 != 0.25) bad |= 32;
  if (s6 != -2.0f) bad |= 64;
  if (dd[0] != 2.5 || dd[1] != 1.0 || dd[2] != -3.0 || dd[3] != 1.0) bad |= 128;
  if (ff[0] != 2.0f || ff[1] != -0.5f || ff[2] != 0.0f) bad |= 256;
  if (plain[0] != 1.5 || plain[1] != -2.5 || plain[2] != 3.0) bad |= 512;
  return bad ? bad & 0x7f ? bad & 0x7f : 1 : 42;
}
