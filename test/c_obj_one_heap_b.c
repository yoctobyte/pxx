/* c_obj_one_heap_b.c -- with c_obj_one_heap_a.c: malloc in one object, free in
   the other. One heap gives the block back; a heap per object never did
   (gcc's xmalloc.o heap grew to 6 GB in cc1plus). */
#include <stdlib.h>
void *ohA_alloc(unsigned long n);
#include <stdio.h>
int main(void) {
  int i, same = 0;
  void *p = ohA_alloc(64), *q;
  free(p);
  for (i = 0; i < 1000; i++) {
    q = ohA_alloc(64);
    if (q == p) same++;
    free(q);
  }
  printf("reuse %d\n", same == 1000);
  return 0;
}
