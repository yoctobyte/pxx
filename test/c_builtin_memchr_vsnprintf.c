/* gcc's __builtin_memchr and __builtin_vsnprintf are the library functions
   (libstdc++'s char_traits and c++locale.h use them). Neither needs a
   declaration of its own: memchr is used without <string.h>. */
#include <stdio.h>
#include <stdarg.h>

static int fmt(char *out, unsigned long n, const char *f, ...)
{
  va_list ap;
  va_start(ap, f);
  int r = __builtin_vsnprintf(out, n, f, ap);
  va_end(ap);
  return r;
}

int main(void)
{
  const char s[] = "hello, world";
  const char *p = __builtin_memchr(s, 'w', sizeof s);
  const char *q = __builtin_memchr(s, 'z', sizeof s);
  char buf[32];
  int r = fmt(buf, sizeof buf, "%d-%s-%.1f", 42, "x", 2.5);
  printf("%ld %d %s %d\n", (long)(p - s), q == 0, buf, r);
  return 0;
}
