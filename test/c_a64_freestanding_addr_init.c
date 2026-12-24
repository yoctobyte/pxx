/* aarch64 --freestanding: file-scope initialisers that hold an ADDRESS are
   baked into .data with R_AARCH64_ABS64, as on x86-64. They were start-up
   stores, which a freestanding object has nothing to run, and were refused:
   54 of the Rainyday aarch64 kernel's 135 units. (No `long v = (long)&g;` here: bug-c-a-cast-address-initialiser-breaks-later-member-access.)
   feature-aarch64-kernel-mode-codegen */
struct list { struct list *next, *prev; };
struct op { const char *name; int (*fn)(int); };

int counter;
int table[4];
static int twice(int x) { return 2 * x; }

int *pcounter = &counter;
int *pthird = &table[2];
int (*pfn)(int) = twice;
struct list head = { &head, &head };
const struct op ops[] = { { "twice", twice }, { 0, 0 } };

int use(void) { return *pcounter + *pthird + pfn(1) + (head.next == &head) + ops[0].fn(2); }
