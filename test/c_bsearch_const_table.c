/* bsearch takes a const table (C11 7.22.5.1: const void *base): a C++
   compile of gcc 15 searches a const array; crtl declared void *base */
#include <stdio.h>
#include <stdlib.h>
static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static const int table[] = { 2, 3, 5, 7, 11, 13 };
int main(void) {
  int key = 7, miss = 8;
  const int *hit = (const int *)bsearch(&key, table, 6, sizeof table[0], cmp);
  const int *no = (const int *)bsearch(&miss, table, 6, sizeof table[0], cmp);
  printf("%d %d\n", hit ? (int)(hit - table) : -1, no ? 1 : 0);
  return 0;
}
