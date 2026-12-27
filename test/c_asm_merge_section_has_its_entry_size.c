/* `.pushsection X,"M",@progbits,8` is a merge section of 8-byte entries:
   gas writes SHF_MERGE and sh_entsize 8. pxx wrote WA and 0, and a link
   kept pxx's .discard.annotate_insn apart from gas's: objtool read one,
   and the annotations in the other were lost (Linux's vmlinux.o:
   "unannotated intra-function call" in entry.o's RSB-stuffing calls).
   The row reads the flags and entry size with readelf, as gas's. */
void annotated(void)
{
    asm volatile ("911:\n\tnop\n"
                  ".pushsection .discard.annotate_insn,\"M\",@progbits,8\n"
                  " .long 911b - .\n .long 2\n"
                  ".popsection\n");
}

/* and the same section from file-scope asm (early_printk.c's) */
void plain(void) { }
asm(".pushsection .discard.annotate_insn,\"M\",@progbits,8\n"
    " .long plain - .\n .long 2\n"
    ".popsection\n");
