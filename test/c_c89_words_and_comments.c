/* strict C90: no // comment, and inline, typeof, asm and restrict are names.
   feature-c-std-c89-and-gnu89 */
#include <stdio.h>
int main (void)
{
  int inline = 1, restrict = 2, typeof = 3, asm = 4;
#ifdef __STDC_VERSION__
  printf ("stdc version\n");
#endif
#ifdef __STRICT_ANSI__
  printf ("strict\n");
#endif
  printf ("%d %d\n", inline + restrict + typeof + asm, 4 //* div */ 2
    + 0);
  return 0;
}
