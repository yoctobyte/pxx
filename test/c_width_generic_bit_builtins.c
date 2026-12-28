/* __builtin_clzg, ctzg, popcountg, ffsg; LINE, FILE, FUNCTION */
#include <stdio.h>
#include <string.h>
static int ln(int l, const char *f, const char *fn){ printf("%d %s %s\n", l, strrchr(f,'/')?strrchr(f,'/')+1:f, fn); return l; }
#define HERE ln(__builtin_LINE(), __builtin_FILE(), __builtin_FUNCTION())
struct s { int a; };
void sub(void){ HERE; }
int main(void){
  unsigned char uc=3; unsigned short us=0x100; unsigned int ui=0x80; unsigned long long ul=1ull<<40; unsigned long long z=0;
  printf("%d %d %d %d\n", __builtin_clzg(uc), __builtin_clzg(us), __builtin_clzg(ui), __builtin_clzg(ul));
  printf("%d %d %d %d\n", __builtin_ctzg(uc), __builtin_ctzg(us), __builtin_ctzg(ui), __builtin_ctzg(ul));
  printf("%d %d %d %d\n", __builtin_popcountg(uc), __builtin_popcountg(us), __builtin_popcountg(ui), __builtin_popcountg(ul));
  printf("%d %d %d\n", __builtin_clzg(z, 77), __builtin_ctzg(z, -1), __builtin_ctzg(ul, -1));
  printf("%d %d %d\n", __builtin_ffsg((signed char)8), __builtin_ffsg(0), __builtin_ffsg(1ll<<50));
  HERE; sub();
  return 0; }
