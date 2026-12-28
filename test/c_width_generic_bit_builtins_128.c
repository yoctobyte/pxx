/* ...of 128 bits */
#include <stdio.h>
#ifdef __SIZEOF_INT128__
static unsigned __int128 w = (unsigned __int128)1 << 100, v = 5;
int n;
static unsigned __int128 next(void) { n++; return w; }
#endif
int main(void) {
  printf("%d %d %d %d\n", __builtin_clzg(w), __builtin_ctzg(w), __builtin_popcountg(w | 7), __builtin_clzg(v));
  int r = __builtin_ctzg(next(), -1); printf("%d %d\n", r, n);
#if __has_builtin(__builtin_clzg) && __has_builtin(__builtin_LINE)
  puts("has");
#endif
  return 0;
}
