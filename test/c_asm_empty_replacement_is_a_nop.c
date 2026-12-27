/* An empty .altinstr_replacement (Linux's alternative("mfence; lfence",
   "", ..) in weak_wrmsr_fence) still needs an address for its label, so
   pxx gives it one byte that no length counts. It was a zero: objtool
   decodes vmlinux.o's merged .altinstr_replacement from its start, the
   zero took the next replacement's first byte into an `add`, and that
   replacement no longer began an instruction ("special: can't find new
   instruction"). A nop decodes alone. The row disassembles the merged
   section after ld -r. --emit-obj. */
void fence(void)
{
    asm volatile ("661:\n\tmfence; lfence\n662:\n"
                  ".pushsection .altinstructions,\"a\"\n"
                  " .long 661b - .\n .long 6641f - .\n .4byte 0x17b\n"
                  " .byte 662b-661b\n .byte 6651f-6641f\n"
                  ".popsection\n"
                  ".pushsection .altinstr_replacement, \"ax\"\n"
                  "6641:\n6651:\n"
                  ".popsection\n" ::: "memory");
}
void swap_in(void)
{
    asm volatile ("661:\n\tnop; nop; nop; nop\n662:\n"
                  ".pushsection .altinstructions,\"a\"\n"
                  " .long 661b - .\n .long 6641f - .\n .4byte 20\n"
                  " .byte 662b-661b\n .byte 6651f-6641f\n"
                  ".popsection\n"
                  ".pushsection .altinstr_replacement, \"ax\"\n"
                  "6641:\n\tswapgs; nop\n6651:\n"
                  ".popsection\n" ::: "memory");
}
