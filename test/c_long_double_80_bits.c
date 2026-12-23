/* long double at 80 bits: literals, arithmetic, conversions, calls */
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
static void hex (const char *n, long double v)
{
  unsigned char b[16]; memset (b, 0, 16); memcpy (b, &v, 10);
  printf ("%s ", n); for (int i = 9; i >= 0; i--) printf ("%02x", b[i]); printf ("\n");
}
long double g = 0.1L, tab[2] = { 1e-3L, -1.23L };
struct s { long double a; int b; } st = { 0.3L, 4 };
static long double add (long double a, long double b) { return a + b; }
static long double va (int n, ...) { va_list ap; va_start (ap, n); long double r = 0; while (n--) r += va_arg (ap, long double); va_end (ap); return r; }
int main (void)
{
  long double a = 0.1L, b = 3; volatile long double one = 1; long long big = 0x7fffffffffffffffLL;
  unsigned long long ub = 0xffffffffffffffffULL;
  hex ("lit", a); hex ("glob", g); hex ("tab0", tab[0]); hex ("tab1", tab[1]); hex ("st", st.a);
  hex ("add", a + b); hex ("sub", a - b); hex ("mul", a * b); hex ("div", one / b); hex ("neg", -a);
  hex ("call", add (a, 0.2L)); hex ("va", va (2, 0.1L, 0.2L));
  hex ("big", big); hex ("ubig", ub); hex ("cmp", (one + 0x1p-60L) > one);
  hex ("inc", a += 1); hex ("tiny", one * 0x1p-16440L); hex ("huge", one * 0x1p16000L);
  printf ("%lld %d %g\n", (long long) ((long double) big), (int) (b / 2), (double) (a * 3));
  printf ("%llu\n", (unsigned long long) ((long double) ub));
  return 0;
}
