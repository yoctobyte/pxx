/* An inline asm replacement that jumps back into its routine (Linux's
   static_cpu_has: ALTERNATIVE "jmp 6f", "jmp %l[t_no]") relocates against
   the code's SECTION symbol plus the offset, as gas writes it. Against the
   routine's own symbol, objtool reads the jump as a sibling call to the
   routine's start, and warns "sibling call from callable instruction with
   modified stack frame" for every one. A call to a function, and an entry
   naming a routine's start, keep the function's symbol. The row reads the
   symbol type of each relocation in .rela.altinstr_replacement. */
extern void helper(void);

int pick(int x)
{
    asm volatile("771:\n\tjmp 772f\n772:\n"
                 ".pushsection .altinstructions,\"a\"\n"
                 " .long 771b - .\n .long 774f - .\n .4byte 42\n"
                 " .byte 772b-771b\n .byte 775f-774f\n"
                 ".popsection\n"
                 ".pushsection .altinstr_replacement, \"ax\"\n"
                 "774:\n\tjmp 772b\n775:\n"
                 ".popsection\n" ::: "memory");
    asm volatile(".pushsection .altinstr_replacement, \"ax\"\n"
                 "\tcall helper\n"
                 ".popsection\n" ::: "rax", "memory");
    return x + 1;
}
