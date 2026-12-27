/* A routine dead code elimination drops leaves its inline asm sections
   behind as nameless data; one that asked for "ax" stayed executable,
   and objtool, which decodes every executable section of Linux's
   vmlinux.o, refused it: "can't decode instruction at
   .data.__pxx_asmsec_N" (init/main.o, a static inline nobody called).
   The row counts the executable sections of the object that are not
   .text: one, the live routine's .altinstr_replacement. --emit-obj -O2. */
static inline void dead_alternative(void)
{
    asm volatile ("661:\n\tnop\n662:\n"
                  ".pushsection .altinstr_replacement, \"ax\"\n"
                  "6641:\n\t.byte 0xf3, 0x41, 0x0f, 0xc7, 0xf8\n6651:\n"
                  ".popsection\n" ::: "memory");
}
static void unused(void) { dead_alternative(); }
void live_alternative(void)
{
    asm volatile ("661:\n\tnop\n662:\n"
                  ".pushsection .altinstr_replacement, \"ax\"\n"
                  "6641:\n\tlfence\n6651:\n"
                  ".popsection\n" ::: "memory");
}
