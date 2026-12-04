/* A declarator after a VLA in the same declaration: systemd's sd-bus
   `char sig[l + 1], *s = sig;`. The VLA arm skipped the loop-tail comma
   arm, so `*s` was never declared. */
#include <stdio.h>
#include <string.h>
static int f(int l, const char *src) {
  char sig[l + 1], *s = sig;
  int n = 7, v[l], k = 2;
  strncpy(sig, src, l);
  sig[l] = '\0';
  for (int i = 0; i < l; i++) v[i] = i * k;
  s++;
  printf("%s %s %d %d %d\n", sig, s, (int)sizeof(sig), n, v[l - 1]);
  return (int)sizeof(v);
}
int main(void) { printf("%d\n", f(3, "abcdef")); return 0; }
