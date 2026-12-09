// 1. p->f () where f is overloaded with a static f declared later (gcc's
//    symtab_node::noninterposable_alias): the object goes to every
//    candidate, not only when the name found first is non-static.
// 2. c ? e1 : e2 with two prvalues of one enum type has that enum type
//    (gcc's TYPE_MODE passed to get_mode_alignment (machine_mode)); it was
//    promoted to int.
#include <stdio.h>

struct sn {
  int v = 7;
  sn *nia(void) { return this; }
  static bool nia(sn *, void *) { return true; }
  static int s(int x) { return x + 1; }
};

enum mm { A, B, C };
struct tc { mm mode : 8; };
static unsigned gma(mm m) { return (unsigned)m * 8; }
static unsigned gma(int) { return 1000; }
static mm vtm(const tc *t) { return t->mode == A ? C : B; }

int main() {
  sn a;
  sn *p = &a;
  tc t;
  t.mode = B;
  tc *q = &t;
  short s1 = 3, s2 = 4;
  printf("%d %d %d %d\n", (int)(p->nia() == p), (int)sn::nia(p, 0), a.s(4), p->s(5));
  printf("%u %u %d\n", gma(q->mode == A ? vtm(q) : q->mode), gma(1 ? vtm(q) : vtm(q)),
         (int)sizeof(1 ? (short)s1 : (short)s2));
  return 0;
}
