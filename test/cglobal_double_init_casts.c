/* Regression: a double/float global initializer with casts but no float
   literal, as the --cxx17 frontend emits them, folded in integers:
   ((double)(3)) / ((double)(2)) was 1.0. And one with no float leaf at all
   folded in Double: double d = 3 / 2 was 1.5, C says 1.0
   (bug-c-cxx17-static-initializers-reading-globals-and-cast-folding). */
static double a = (((double)(3)) / ((double)(2)));   /* 1.5  */
static double e = ((float)(1)) / 4;                  /* 0.25 */
static double d = 3 / 2;                             /* 1.0  */
static double f = -7 / 2;                            /* -3.0 */
static float  g = 9 / 4;                             /* 2.0  */
static double c = (double)3 / 2;                     /* 1.5  */
static double h = 100;                               /* 100  */

int main(void) {
  if (a != 1.5)   return 1;
  if (e != 0.25)  return 2;
  if (d != 1.0)   return 3;
  if (f != -3.0)  return 4;
  if (g != 2.0f)  return 5;
  if (c != 1.5)   return 6;
  if (h != 100.0) return 7;
  return 42;
}
