/* A named label inside a function's inline asm, its address taken from C
   through an extern declaration: Linux's alternative.c `int3_selftest_ip:`
   (int3_selftest, read by int3_exception_notify). In an x86-64 object it
   is a symbol at the label's code offset. gas makes it local; here it
   takes over the import's slot and is global. The row links pxx's object
   with gcc's main and runs it: the address is inside probe, two bytes in,
   and a call to it runs the bytes after the label. */
extern int lbl_after_two(void);
int probe(void)
{
    int r;
    asm volatile ("nop; nop\n\t"
                  "lbl_after_two:\n\t"
                  "movl $42, %%eax\n\t"
                  "ret\n\t"
                  : "=a"(r));
    return r;
}
unsigned long label_offset(void)
{
    return (unsigned long)&lbl_after_two - (unsigned long)&probe;
}
int (*label_fn(void))(void) { return lbl_after_two; }
