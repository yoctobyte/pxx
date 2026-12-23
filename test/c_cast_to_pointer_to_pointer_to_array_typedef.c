/* `(Q **)e` with Q an array typedef: `*(Q **)e` is a pointer to the array,
   and `*` of that decays. pxx's cast carried no shape at two stars, so
   `(*(*(Q **) &x))[0]` loaded the array's first element as its address.
   libuv's queue.h is this shape (typedef void *QUEUE[2]; QUEUE_NEXT(q) is
   (*(QUEUE **) &((*(q))[0])), nested in QUEUE_PREV_NEXT): QUEUE_INSERT_TAIL
   lost elements and cmake's event loop spun.
   bug-c-a-cast-to-a-pointer-to-pointer-to-array-has-no-shape */
#include <stdio.h>
typedef void *QUEUE[2];
#define QUEUE_NEXT(q)       (*(QUEUE **) &((*(q))[0]))
#define QUEUE_PREV(q)       (*(QUEUE **) &((*(q))[1]))
#define QUEUE_PREV_NEXT(q)  (QUEUE_NEXT(QUEUE_PREV(q)))
#define QUEUE_INIT(q) do { QUEUE_NEXT(q) = (q); QUEUE_PREV(q) = (q); } while (0)
#define QUEUE_INSERT_TAIL(h, q) do { QUEUE_NEXT(q) = (h); QUEUE_PREV(q) = QUEUE_PREV(h); \
    QUEUE_PREV_NEXT(q) = (q); QUEUE_PREV(h) = (q); } while (0)
#define QUEUE_FOREACH(q, h) for ((q) = QUEUE_NEXT(h); (q) != (h); (q) = QUEUE_NEXT(q))
struct item { int v; QUEUE q; };
typedef int I3[3];
int main (void) {
  QUEUE head; struct item it[4]; QUEUE *q; int i, n = 0, sum = 0;
  QUEUE_INIT (&head);
  for (i = 0; i < 4; i++) { it[i].v = i + 1; QUEUE_INIT (&it[i].q); QUEUE_INSERT_TAIL (&head, &it[i].q); }
  QUEUE_FOREACH (q, &head) { n++; sum = sum * 10 + ((struct item *) ((char *) q - (char *) &((struct item *) 0)->q))->v; }
  printf ("n=%d order=%d last=%d\n", n, sum, QUEUE_PREV (&head) == &it[3].q);
  I3 row = { 7, 8, 9 }; I3 *rp = &row; void *slot = rp;
  int *e = &((*(*(I3 **) &slot))[2]);
  printf ("e=%d %d\n", *e, e == &row[2]);
  return 0;
}
