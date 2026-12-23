/* x86-64 psABI 3.1.2: an array variable of at least 16 bytes is 16-aligned. */
#include <stdio.h>
#include <stdint.h>
static int bad;
static void chk (const void *p, int n) { if ((uintptr_t) p % n) { bad++; printf ("%d\n", n); } }
char c0; char g1[16]; char c1; static char g2[17]; char c2 = 1; char g3[16] = "abc"; static char c3 = 2; static unsigned char g4[20] = { 1 };
char c4; int g5[4]; char c5; short g6[3][3]; const char c6 = 3; const char g7[16] = "x"; char c7; char *g8[2]; struct s3 { char x[3]; } g9[6];
int main (void)
{
  char d0; char l1[16]; char d1; int l2[4]; char d2; char l3[2][9]; static char d3; static char l4[16]; static char d4 = 1; static char l5[18] = "q"; char d5; char l6[] = "0123456789abcdef";
  chk (g1, 16); chk (g2, 16); chk (g3, 16); chk (g4, 16); chk (g5, 16); chk (g6, 16); chk (g7, 16); chk (g8, 16); chk (g9, 16);
  chk (l1, 16); chk (l2, 16); chk (l3, 16); chk (l4, 16); chk (l5, 16); chk (l6, 16);
  printf ("bad %d %d\n", bad, (int) sizeof (struct { char c; char a[16]; }));
  return 0;
}
