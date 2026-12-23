/* Float constants in a file-scope INTEGER array initializer convert to the
   element type, toward zero (C 6.7.9, 6.3.1.4). pixman's filter-reduction
   test builds its table as `pixman_double_to_fixed (-0.5)`, that is
   `(pixman_fixed_t) ((-0.5) * 65536.0)`: pxx dropped the whole list, the
   table read as zeros and was sized one element.
   bug-c-a-float-constant-in-an-integer-array-initializer-was-zero */
#include <stdio.h>
#include <stdint.h>
typedef int32_t fixed;
#define D2F(d) ((fixed) ((d) * 65536.0))
static const fixed tab[] = { D2F(-1.0), D2F(-0.5), D2F(-1/3.0), D2F(0.0), D2F(1.5), D2F(3.0) };
static int plain[] = { 2.0 * 3.0, 2.5, -2.5, 7 };
static int casts[] = { 1, (int)6.9, (int)(-6.9), 3 };
static unsigned char bytes[] = { 255.9, (unsigned char)200.7, 1.5 };
static _Bool flags[] = { 0.5, 0.0, 2.0 };
static long wide[] = { 1e10, (long)-3e9 };
int main(void)
{
    unsigned i;
    for (i = 0; i < sizeof tab / sizeof tab[0]; i++) printf("%d ", tab[i]);
    printf("| %d\n", (int)(sizeof tab / sizeof tab[0]));
    for (i = 0; i < 4; i++) printf("%d ", plain[i]);
    for (i = 0; i < 4; i++) printf("%d ", casts[i]);
    printf("\n%d %d %d | %d %d %d | %ld %ld\n", bytes[0], bytes[1], bytes[2],
           flags[0], flags[1], flags[2], wide[0], wide[1]);
    return 0;
}
