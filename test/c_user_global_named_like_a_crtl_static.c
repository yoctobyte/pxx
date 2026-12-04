/* A program's own globals named like crtl's file-scope statics (ctype.c
   ctype_tab, time.c asctime_buf and tm_buf) are separate objects (C 6.2.2),
   and crtl keeps reading its own.
   bug-c-a-user-global-named-like-a-crtl-static-reads-crtl-s-value; gcc is
   the oracle. */
#include <stdio.h>
#include <ctype.h>
#include <time.h>
int ctype_tab = 42;          /* crtl ctype.c: static const unsigned char ctype_tab[128] */
char asctime_buf[8] = "mine";/* crtl time.c static */
static int tm_buf = 7;       /* a static of the main source vs crtl's static */
int main(void) {
  struct tm t = {0}; t.tm_year = 100; t.tm_mday = 1;
  ctype_tab++;
  printf("%d %s %d %d %d\n", ctype_tab, asctime_buf, tm_buf, isalpha('a') != 0, isdigit('a') != 0);
  printf("%s", asctime(&t));
  return 0; }
