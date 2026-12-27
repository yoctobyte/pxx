/* An inline asm section gets the ELF flags its .pushsection names, as
   gas gives them: "ax" is code, "a" read-only data, "aw" writable. pxx
   placed every one in writable data (WA), and objtool, which decodes
   only executable sections, refused Linux's vmlinux.o:
   "special: can't find new instruction" for .altinstr_replacement.
   --emit-obj; the row reads the flags with readelf. */
void with_alternative(void)
{
    asm volatile ("661:\n\tnop\n662:\n"
                  ".pushsection .altinstructions,\"a\"\n"
                  " .long 661b - .\n .long 6641f - .\n .4byte 20\n"
                  " .byte 662b-661b\n .byte 6651f-6641f\n"
                  ".popsection\n"
                  ".pushsection .altinstr_replacement, \"ax\"\n"
                  "6641:\n\tlfence\n6651:\n"
                  ".popsection\n"
                  ".pushsection .asm_rw, \"aw\"\n"
                  " .long 7\n"
                  ".popsection\n" ::: "memory");
}
