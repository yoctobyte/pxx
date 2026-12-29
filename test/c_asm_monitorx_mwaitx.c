/* The bytes of monitorx and mwaitx, read back and never run (x86-64). */
#include <stdio.h>
static void insns(int go) {
  if (go) { __asm__ volatile("monitorx" :: "a"(0), "c"(0), "d"(0)); __asm__ volatile("mwaitx" :: "a"(0), "b"(0), "c"(0)); }
}
int main(int argc, char **argv) {
  const unsigned char *p = (const unsigned char *)insns; int i, m = 0, w = 0;
  if (argc > 5) insns(1);
  for (i = 0; i < 400 && !w; i++) {
    if (p[i] == 0x0f && p[i + 1] == 0x01 && p[i + 2] == 0xfa) m = 1;
    if (p[i] == 0x0f && p[i + 1] == 0x01 && p[i + 2] == 0xfb) w = 1;
  }
  printf("%d %d\n", m, w); return 0; }
