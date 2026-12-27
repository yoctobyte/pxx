/* A replacement `call helper` (Linux's ALTERNATIVE("", "call write_ibpb",
   X86_FEATURE_IBPB)) is a 4-byte PC32 relocation. Inline asm sections are
   packed at alignment 1, as gas's, and when the next asm's
   .altinstructions entry was stored (its `771b - .` words resolved), the
   drop of overwritten relocations took any relocation within 8 bytes of it,
   a pointer's width: the call's went too, and the replacement read
   `e8 00 00 00 00`, a call to the next byte (objtool: "unsupported call to
   non-function"). The store was the entry of the asm after it, in a
   static inline routine nobody calls (second), whose pending words are
   filled at the end of the unit. The row counts the relocations that name
   helper in .rela.altinstr_replacement. */
extern void helper(void);

#define ALT(oldinstr, newinstr)                                        \
    "771:\n\t" oldinstr "\n772:\n"                                     \
    ".pushsection .altinstructions,\"a\"\n"                            \
    " .long 771b - .\n .long 774f - .\n .4byte 42\n"                   \
    " .byte 772b-771b\n .byte 775f-774f\n"                             \
    ".popsection\n"                                                    \
    ".pushsection .altinstr_replacement, \"ax\"\n"                     \
    "774:\n\t" newinstr "\n775:\n"                                     \
    ".popsection\n"

static inline void first(void)
{
    asm volatile(ALT("", "call helper") ::: "rax", "rcx", "rdx", "memory");
}

static inline void second(void)
{
    asm volatile(ALT("nop; nop; nop", "lfence") ::: "memory");
}

static inline void third(void)
{
    asm volatile(ALT("", "call helper") ::: "rax", "rcx", "rdx", "memory");
    asm volatile(ALT("nop; nop; nop", "mfence") ::: "memory");
}

void user(int x)
{
    if (x & 1) first();
    if (x & 4) third();
}
