/* gcc half of c_freestanding_static_data_grub: reads the pxx object's data
   through its own accessors, so pxx's record layout is the one used. */
#include <stdio.h>
unsigned long tabv(int); const char *vs(int, int); const char *ve(int); int vn(int);
int ovp(unsigned long, unsigned long);
int main(void) {
  for (int i = 0; i < 3; i++) printf("%lx ", tabv(i));
  for (int i = 0; i < 2; i++) printf("| %s %s %s %d ", vs(i, 0), vs(i, vn(i) / 10 - 1), ve(i), vn(i));
  printf("| %s | %d %d %d\n", vs(0, 1) ? "?" : "nul", ovp(70000, 70000), ovp(3, 4), ovp(~0UL, 1));
  return 0;
}
