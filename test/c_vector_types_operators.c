#include <stdio.h>
#include <string.h>
typedef int v4si __attribute__ ((vector_size (16)));
typedef float v4sf __attribute__ ((vector_size (16)));
typedef unsigned char v16qi __attribute__ ((__vector_size__ (16)));
typedef long long v2di __attribute__ ((vector_size (16)));
typedef double v4df __attribute__ ((vector_size (32)));
typedef short v4hi __attribute__ ((vector_size (8)));
static void pi (const char *n, v4si v) { printf ("%s %d %d %d %d\n", n, v[0], v[1], v[2], v[3]); }
static void pf (const char *n, v4sf v) { printf ("%s %g %g %g %g\n", n, v[0], v[1], v[2], v[3]); }
static v4si g = { 1, 2, 3, 4 };
static const v4sf gf = { 0.5f, 1.5f };
struct s { char c; v4si v; v4hi h; };
static v4si add (v4si a, v4si b) { return a + b; }
int main (void)
{
  int i0 = 0; v4si a = { 10, -20, 30 }, b = g;
  printf ("%zu %zu %zu %zu %zu\n", sizeof (v4si), sizeof (v4df), __alignof__ (v4df), sizeof (struct s), sizeof (a == b));
  pi ("add", add (a, b)); pi ("sub", a - b); pi ("mul", a * b); pi ("div", a / b); pi ("mod", a % b);
  pi ("shl", b << 2); pi ("shr", a >> b); pi ("and", a & b); pi ("or", a | b); pi ("xor", a ^ b);
  pi ("neg", -a); pi ("not", ~a); pi ("scal", a + 1); pi ("lscal", 100 - a);
  pi ("eq", a == b); pi ("lt", a < b); pi ("ge", a >= b); pi ("ne", b != g);
  a += b; pi ("+=", a); a <<= 1; pi ("<<=", a); a[2] = 99; a[1]++; pi ("elt", a);
  v4sf f = gf * 2.0f + 1.0f; pf ("flt", f); pi ("fcmp", f > gf); pf ("fdiv", 1.0f / f);
  v2di d = (v2di) a; printf ("cast %llx %llx\n", (unsigned long long) d[0], (unsigned long long) d[1]);
  v16qi q = (v16qi) g; printf ("q %d %d %d\n", q[0], q[4], q[15]);
  q += 250; printf ("wrap %d %d\n", q[0], q[4]);
  v4df w = { 1, 2, 3, 4 }; w = w * w; printf ("w %g %g\n", w[2], w[3]);
  v4hi h = (v4hi) 0x0004000300020001LL; printf ("h %d %d %d\n", h[0], h[3], (h * h)[2]);
  long long back = (long long) h; printf ("back %llx\n", back);
  pi ("shuf", __builtin_shuffle (g, (v4si) { 3, 2, 1, 0 })); pi ("shuf2", __builtin_shuffle (g, b * 10, (v4si) { 0, 4, 1, 5 }));
  pi ("cond", i0 ? g : -g); pi ("lit", (v4si) { 7, 8 }); v4si *p = &a; pi ("ptr", *p + p[0]); int i = 2; printf ("%d\n", (*p)[i]);
  struct s x = { 1, { 5, 6, 7, 8 }, { 1, 2, 3, 4 } }; x.v = x.v + x.v; pi ("mem", x.v); printf ("%d\n", x.h[3]);
  __typeof__ (a) z = a; z++; --z; pi ("inc", z--); pi ("dec", z); v4sf cv = __builtin_convertvector (g, v4sf); pf ("conv", cv);
  v4si arr[2] = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } }; pi ("arr", arr[0] + arr[1]); __attribute__ ((vector_size (8))) int two = { 3, 4 }; printf ("%d\n", (two + two)[1]);
  return 0;
}
