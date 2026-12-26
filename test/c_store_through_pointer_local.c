/* `p->f = v;` with p a plain pointer local or parameter stores through rcx
   loaded from p, with no push/pop of the value; every field width, and a
   pointer reassigned in the body. Output matches gcc.
   feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc */
#include <stdio.h>
struct s { char c; short h; int i; long l; void *p; unsigned char u; };
static void stp_fill(struct s *p, int k, struct s *q) {
  struct s *r = q;
  p->c = (char)(k * 3); p->h = (short)(k * -700); p->i = k * 100000; p->l = (long)k << 40;
  p->p = r; p->u = (unsigned char)(k + 250);
  r->i = p->i + 1; r->c = p->c - 1;
  p = r; p->l = -k;
}
int main(void) {
  struct s a = {0}, b = {0}; int k;
  for (k = 1; k < 4; k++) stp_fill(&a, k, &b);
  printf("%d %d %d %ld %d %d | %d %d %ld\n", a.c, a.h, a.i, a.l, a.p == &b, a.u, b.c, b.i, b.l);
  return 0;
}
