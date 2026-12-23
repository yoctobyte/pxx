/* pxx --link lays every input's .eh_frame out as the link set pxx_eh_frame,
   zero-terminated (what crtbegin/crtend give a GNU link): walking the
   records from __start_pxx_eh_frame must meet the zero length word exactly
   at __stop_pxx_eh_frame, over both objects' CIEs and FDEs. Built by the
   host gcc (it writes .eh_frame); with link_eh_frame_set_b.c.
   feature-nodisx-gcc-4-7-4-built-by-pxx */
#include <stdio.h>
extern char __start_pxx_eh_frame[], __stop_pxx_eh_frame[];
int other(int);
int main(void) {
  const unsigned char *p = (const unsigned char *)__start_pxx_eh_frame;
  int cies = 0, fdes = 0;
  for (;;) {
    unsigned len = *(const unsigned *)p;
    if (len == 0) break;
    if (*(const unsigned *)(p + 4) == 0) cies++; else fdes++;
    p += 4 + len;
  }
  printf("eh_frame set: %s\n", cies >= 2 && fdes >= 2 &&
         p == (const unsigned char *)__stop_pxx_eh_frame && other(2) == 7 ? "ok" : "BROKEN");
  return 0;
}
