/* A program's own struct tags and typedefs named like those of crtl's
   headers (struct option, passwd, utsname; regex_t, ENTRY), in a one-compile
   build whose pulled crtl sources define them their own way: two
   translation units, two types each. getopt still uses crtl's.
   bug-c-crtl-sources-share-their-header-tags-with-the-program; gcc is the
   oracle. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
typedef struct { int a, b, c; } regex_t;     /* crtl's regex.h has its own */
typedef double ENTRY;                          /* crtl's search.h has its own */
struct option { int type; const char *long_name; void *value; };
struct passwd { char tag[3]; long n; };
struct utsname { short v; };
int main(int argc, char **argv) {
  regex_t r = {1, 2, 3}; ENTRY e = 2.5; struct option o = {7, "x", &r}; struct passwd pw = {"ab", 40}; struct utsname u = {9};
  int c, n = 0; char *av[] = {"p", "-a", "-b", "zz", 0};
  while ((c = getopt(4, av, "ab:")) != -1) n += c;
  char buf[32]; snprintf(buf, sizeof buf, "%s", "ok"); 
  printf("%d %d %d %.1f %d %s %ld %d %d %s %d %zu\n", r.a, r.b, r.c, e, o.type, pw.tag, pw.n, u.v, n, buf, getpid() > 0, strlen(o.long_name));
  qsort(0, 0, 1, 0);
  return 0;
}
