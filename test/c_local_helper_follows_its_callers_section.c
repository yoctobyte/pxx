/* A static helper that only __init code calls (memblock.h's `static inline`
   memblock_alloc_node, which calls __init memblock_alloc_try_nid) is
   inlined by gcc. pxx emits it out of line, and in .text it is a reference
   from .text to .init.text that modpost refuses (mm/sparse.c). Under
   --function-sections such a helper, whose address nothing takes, goes to
   its callers' section; called from .init.text and .ref.text (a __ref
   caller) it goes to .ref.text, which both may reach. A helper that plain
   code also calls, or whose address is taken, stays in .text. The row
   reads each function's section. */
extern void *alloc_try(unsigned long size, int nid) __attribute__((section(".init.text")));

static void *alloc_node(unsigned long size, int nid) { return alloc_try(size, nid); }
static void *alloc_inner(unsigned long size) { return alloc_node(size, 0); }
static void *alloc_both(unsigned long size) { return alloc_try(size, 1); }
static void *alloc_plain(unsigned long size) { return alloc_try(size, 2); }
static void *alloc_taken(unsigned long size) { return alloc_try(size, 3); }

void *(*hook)(unsigned long) = alloc_taken;

void * __attribute__((section(".init.text"))) setup(unsigned long n)
{
    return alloc_inner(n) ? alloc_both(n) : alloc_plain(n);
}

void * __attribute__((section(".ref.text"))) late(unsigned long n)
{
    return alloc_both(n);
}

void *plain(unsigned long n) { return alloc_plain(n) ? alloc_taken(n) : 0; }
