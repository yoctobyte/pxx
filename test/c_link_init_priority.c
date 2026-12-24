/* constructor(N) priorities through pxx --link: gcc puts them in
   .init_array.N, run lowest first and before plain .init_array whatever the
   link order (libstdc++ 14 sets up its iostreams at 90). Compiled by gcc
   twice: A (plain constructor, main) first in the link, B (101 and 200)
   second. Expected: "order: 101 200 plain". */
#include <stdio.h>
#ifdef SECOND
extern char seen[]; extern int nseen;
__attribute__((constructor(200))) static void c200(void) { seen[nseen++] = '2'; }
__attribute__((constructor(101))) static void c101(void) { seen[nseen++] = '1'; }
#else
char seen[8]; int nseen;
__attribute__((constructor)) static void cplain(void) { seen[nseen++] = 'p'; }
int main(void) {
  int i;
  printf("order:");
  for (i = 0; i < nseen; i++)
    printf(" %s", seen[i] == '1' ? "101" : seen[i] == '2' ? "200" : "plain");
  printf("\n");
  return 0;
}
#endif
