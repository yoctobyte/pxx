#include <wchar.h>
#include <stdio.h>
#include <string.h>
#include <mntent.h>
#include <sys/stat.h>
int main(void) {
  const char *s = "abc"; wchar_t w[8]; mbstate_t st; memset(&st, 0, sizeof st);
  size_t n = mbsrtowcs(w, &s, 8, &st);
  const char *t = "abcdef"; size_t m = mbsrtowcs(w, &t, 2, &st);
  printf("%zu %d %d %zu %s %d %s\n", n, s == NULL, w[0] == L'a', m, t, (S_IEXEC|S_IWRITE|S_IREAD) == 0700, MOUNTED);
  return 0;
}
