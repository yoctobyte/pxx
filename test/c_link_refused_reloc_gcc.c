/* gcc side: an 8-bit absolute relocation (R_X86_64_8), which pxx --link
   refuses. The refused link must leave no output.
   (Until 2026-12-23 this was R_X86_64_32, `movl $gv`; --link takes that
   now, as ld does for a static image below 4 GB.)
   bug-a-link-leaves-a-truncated-executable-after-a-refused-relocation */
int gv = 5;
long sink;
int get(void) { long r; __asm__ volatile("movb $gv, %%al" : "=a"(r)); sink = r; return gv; }
