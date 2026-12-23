/* sizeof, _Generic and typeof of promoted, cast and comma expressions. */
#include <stdio.h>
_Bool b; char c; short s; unsigned short us; int i; long l; float f; double d; char a[7]; struct { int x : 3; char y; } st; char *p;
#define S(e) printf ("%d ", (int) sizeof (e))
int main (void)
{
  S (+s); S (-c); S (~us); S (!l); S (+b); S (+f); S (+l); S ((_Bool) l); S ((char) l); S ((short) i); S ((long) c); puts ("");
  S ((c, l)); S ((l, c)); S ((i, s)); S ((l, d)); S ((l, i, c)); S ((i, a)); S ((c, p)); S ((l, +s)); puts ("");
  S (c + c); S (s ? c : c); S (i ? s : s); S (i ? c : l); S (i ? b : b); S (i ? 1 : 2.0); S (i ? f : i); S (c << 1); S (c << l); S (l << c); S (s++); S (s = l); S (s += l); S (c == l); S (c && l); puts ("");
  S (a + 0); S (*a); S (&a); S (a[1]); S ('a'); S (1.0f); S (1u); S (1ul); S (f * f); S (f * i); S (f * d); S (p - p); S (&i == 0); S ((b)); S (b = 3); S (-b); S ((s)); S ((s, s)); puts ("");
  S (*p++); S (-s); S (-(s)); S (~(c)); S (+(c)); S (-(us)); S (s * 1); S (st.y); S (+st.y); S (+st.x); puts ("");
  printf ("%d %d %d\n", _Generic (+s, short: 1, int: 2, default: 3), _Generic (-c, char: 1, int: 2, default: 3), _Generic ((l, c), char: 1, int: 2, long: 4, default: 3));
  __typeof__ (+s) t = 100000; __typeof__ ((l, s)) t2 = 70000; __typeof__ ((_Bool) i) t3 = 9; printf ("%d %d %d\n", t, t2, t3);
  return 0;
}
