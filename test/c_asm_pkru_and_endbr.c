/* rdpkru / wrpkru (Linux's read_pkru, write_pkru: fpu/xstate.c,
   process_64.c, mm/fault.c and six more) and endbr64 / endbr32
   (alternative.c's CET selftest). --emit-obj; the row reads objdump. */
unsigned int rd(void) { unsigned int eax, edx; unsigned int ecx = 0; asm volatile("rdpkru" : "=a"(eax), "=d"(edx) : "c"(ecx)); return eax; }
void wr(unsigned int pkru) { asm volatile("wrpkru" : : "a"(pkru), "c"(0), "d"(0)); }
void pad(void) { asm volatile("endbr64\n\tendbr32"); }
