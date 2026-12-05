/* -O3: a register-resident C local's frame slot is dead, so its store is
 * skipped (ResidentSlotIsDead). Only a local the scope-exit sweep really
 * releases keeps the slot; asking the sweep's whole population kept every
 * local's store since 039c24b386. The Makefile row builds this with
 * PXXDBG=a.poisonslot:*, which fills each dead slot with garbage after the
 * store: the output must still be gcc's, and the poison must be there. */
#include <stdio.h>
struct m { struct m *next; long a, b; };
static struct m nodes[8];
static struct m *head;
static int ok(long b, long key) { return b > key; }
static struct m *find(long key) {
  struct m *best = 0;
  for (int i = 0; i < 2 && !best; i++)
    for (struct m *p = head; p; p = p->next)
      if (p->a == key && ok(p->b, key)) best = p;
  return best;
}
static long sum(int n) { long s = 0; int k = 1; while (k <= n) { s += k * k; k++; } return s; }
int main(void) {
  for (int i = 0; i < 8; i++) { nodes[i].a = i % 3; nodes[i].b = i; nodes[i].next = i < 7 ? &nodes[i + 1] : 0; }
  head = &nodes[0];
  struct m *f = find(2);
  printf("%ld %ld %ld\n", f ? f->b : -1L, sum(10), sum(100));
  return 0;
}
