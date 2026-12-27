/* An inline asm section gets the alignment its asm asks for (.balign),
   1 by default as gas's. Linux's .altinstructions entries are 14 bytes
   and walked back to back across objects: a 28-byte section took 4 (the
   largest power of two dividing its size), the linker padded the 14-byte
   one before it, and objtool refused vmlinux.o (".altinstructions size
   not a multiple of 14"). The row links this object with `ld -r` and reads
   the section sizes: 14 + 28 = 42, and the .balign 8 section aligned 8. */
void one(void)
{
    asm volatile ("1: nop\n\t"
                  ".pushsection .altinstr_t,\"a\"\n\t"
                  ".long 1b - .\n\t.long 0\n\t.long 5\n\t.byte 1, 1\n\t"
                  ".popsection\n\t"
                  ".pushsection .alt_al8,\"a\"\n\t.balign 8\n\t.quad 7\n\t.popsection");
}
void two(void)
{
    asm volatile ("2: nop\n\t3: nop\n\t"
                  ".pushsection .altinstr_t,\"a\"\n\t"
                  ".long 2b - .\n\t.long 0\n\t.long 6\n\t.byte 1, 1\n\t"
                  ".long 3b - .\n\t.long 0\n\t.long 7\n\t.byte 1, 1\n\t"
                  ".popsection");
}
