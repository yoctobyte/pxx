/* A pointer member initialised by an INTEGER cast to a pointer plus a
   constant, Linux's TIMER_ENTRY_STATIC `(void *)0x300 + POISON_POINTER_DELTA`
   in DEFINE_TIMER. Nothing bakes it as an address; it is the plain value.
   The integer-sum arm of CBakeAddrValue had `a and b = c and d` unbracketed
   (`=` binds looser than `and`), so with both halves false it returned True
   with no relocation kind or target set: the landed compiler gave .next and
   .pprev a relocation to stray data, and the pxx-built compiler crashed on
   ten kernel files. --emit-obj --freestanding; the row reads .data.n. */
struct node { struct node *next; void *pprev; int k; };
static int seen = 5;
static int *other = &seen;
struct node n = { .next = (void *)0x300 + 0, .pprev = (void *)0x122 + 0x10, .k = 1 };
int get(void) { return *other + n.k; }
