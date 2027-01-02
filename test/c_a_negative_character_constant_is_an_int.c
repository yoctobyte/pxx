/* in a constant expression '\xfe' was read as a literal of 2^63 or more, an
   unsigned long: bug-c-a-negative-character-constant-folds-as-unsigned-long */
#include <stdio.h>
unsigned long long big[] = { 0xffffffffffffffffULL };
enum { E1 = '\xfe' }; enum { E5 = E1 }; enum { E6 = ~0ULL, E7 = '\xfe' };
enum { E8 = 0xffffffffffffffffULL == 1 ? 1 : '\xfd' }; enum { D1 = '\xf0' / 4, D2 = '\xf0' < 0, D3 = '\xf0' >> 2, D4 = '\xff' % 3 };
int ga[] = { '\xf0' / 4, '\xf0' < 1, 18446744073709551615ULL > '\x01' }; static char ca['\xff' < 0 ? 3 : 9]; struct { int b : ('\xfe' < 1) + 4; } bf = { -5 };
_Static_assert('\xff' < 0, "int");
int main(void) {
  printf("%d %d %d %d\n", (int)sizeof E1, (int)sizeof E5, (int)(E6 > 5) + (E7 == -2), (int)sizeof E8);
  printf("%d %d %d %d %d\n", E1, E5, E8, E1 < 0, E5 < 0);
  printf("%d %d %d %d\n", D1, D2, D3, D4);
  printf("%d %d %d %d %d\n", ga[0], ga[1], ga[2], (int)sizeof ca, bf.b);
  switch (-2) { case '\xfe': puts("case"); break; default: puts("no"); }
  return 0;
}
