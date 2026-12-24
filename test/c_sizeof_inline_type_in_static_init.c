/* sizeof of a type spelled in place, as an element of a file-scope array: the
   whole table was 0. */
#include <stdio.h>
unsigned long a = sizeof(struct { int q, r; }), b[2] = { 1, sizeof(struct { char c; long l; }) };
unsigned long c = sizeof(union { int i; char z[12]; }), d = sizeof(struct { int q, r; }[3]);
unsigned long e = sizeof(struct tg { short s[5]; }), f = sizeof(struct tg), g = sizeof(enum { AA, BB }), h = _Alignof(struct { char c; long l; });
struct x { unsigned long v; } x = { sizeof(struct { int q, r; }) };
int un[] = { 3, sizeof(struct uu { int q, r; }), 1 ? 4 : 5 };
char arr[sizeof(struct { int q, r; })];
enum { EN = sizeof(struct { int q, r, s; }) };
int main(void) {
  static unsigned long k = sizeof(struct { int q, r; });
  printf("%lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %d %lu %lu %d\n", a, b[1], c, d, e, f, g, h, x.v, (unsigned long)sizeof arr, EN, k, (unsigned long)sizeof(struct { int q, r; }), BB);
  printf("%d %d %d\n", (int)(sizeof un / sizeof un[0]), un[1], un[2]);
  return 0;
}
