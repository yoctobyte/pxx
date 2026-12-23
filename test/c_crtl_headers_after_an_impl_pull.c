/* <stdlib.h>'s implementation reads <unistd.h>, <stdio.h> and <termios.h> for
   itself. The program's own #include of them still defines every macro, also
   one that two headers define (SEEK_CUR). */
#include <stdlib.h>
#ifdef SEEK_CUR
#error stdlib.h defined SEEK_CUR
#endif
#include <stdio.h>
static int whence[] = { SEEK_SET, SEEK_CUR, SEEK_END };
#include <termios.h>
static int winsize = TIOCGWINSZ != 0;
#include <unistd.h>
static int modes[] = { F_OK, X_OK, W_OK, R_OK };
int main (void)
{
  printf ("%d %d %d\n", whence[0], whence[1], whence[2]);
  printf ("%d %d %d %d %d\n", modes[0], modes[1], modes[2], modes[3], winsize);
  return EXIT_SUCCESS;
}
