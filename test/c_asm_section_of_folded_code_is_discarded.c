/* An inline asm in an arm the compiler folds away still had its
   .pushsection data laid out, with the `661b - .` back to its code never
   relocated: Linux's __access_ok (`if (__builtin_constant_p(size <= PAGE_SIZE)
   && ..)` with an asm in each arm), and objtool refused vmlinux.o
   (".altinstructions: can't find orig reloc"). gcc emits no entry for code
   it dropped; pxx moves the region to .discard.pxx.deadasm, which a kernel
   link discards. The row checks that every .alt_t entry left has its
   relocation. --emit-obj. */
#define ENTRY(feat) \
    asm volatile ("661:\n\tnop\n662:\n" \
                  ".pushsection .alt_t,\"a\"\n" \
                  " .long 661b - .\n .4byte " #feat "\n" \
                  ".popsection\n" ::: "memory")
static inline __attribute__((always_inline)) int pick(unsigned long n)
{
    if (__builtin_constant_p(n) && n <= 8) { ENTRY(1); return 1; }
    ENTRY(2);
    return 2;
}
int one(void) { return pick(4); }
int two(unsigned long n) { if (0) ENTRY(3); return pick(n); }
