/* Casts of negative floats, and to plain char, in constant expressions. */
#include <stdio.h>
int a = (int) -2.9, b = (unsigned char) 300, c = (int) (char) 65.5, d = (int) 65.5, e = (char) 65.5 + 1, f = 1 + (int) -2.9;
int g = (char) 300, h = (char) 200, i[] = { (char) 300, (char) 200, (char) 65.5, (short) 65.5 };
enum { E = (char) 300, F = (char) 200, G = (char) 65.5 };
int main (void)
{
  static int s = (char) 65.5;
  printf ("%d %d %d %d %d %d\n", a, b, c, d, e, f);
  printf ("%d %d %d %d %d %d %d %d %d %d\n", g, h, i[0], i[1], i[2], i[3], E, F, G, s);
  return 0;
}
