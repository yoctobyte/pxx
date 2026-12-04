/* GLOB_BRACE against glibc: each `{a,b}' alternative globbed and sorted on
   its own, in brace order; nested and repeated braces; an escaped brace or
   comma; an unclosed brace globbed literally; NOCHECK / NOMAGIC falling
   back on the pattern as written; GLOB_APPEND and GLOB_DOOFFS kept. */
#define _GNU_SOURCE 1
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
static char dir[] = "/tmp/pxx-gbrace-XXXXXX";
static void show(const char *pat, int flags) {
  char p[512]; glob_t g; memset(&g, 0, sizeof g);
  snprintf(p, sizeof p, "%s/%s", dir, pat);
  int r = glob(p, flags, NULL, &g);
  printf("%-22s %d %zu:", pat, r, g.gl_pathc);
  for (size_t i = 0; i < g.gl_pathc; i++) printf(" %s", g.gl_pathv[i] + strlen(dir) + 1);
  printf("\n");
  if (r == 0) globfree(&g);
}
int main(void) {
  const char *files[] = { "a.conf", "b.conf", "c.list", "d.list", "x1", "x2", "y1", "{z}", "e,f", "sub/k.conf", "sub/m.list" };
  char p[512];
  if (!mkdtemp(dir)) return 1;
  snprintf(p, sizeof p, "%s/sub", dir); mkdir(p, 0755);
  for (size_t i = 0; i < sizeof files / sizeof *files; i++) {
    snprintf(p, sizeof p, "%s/%s", dir, files[i]); fclose(fopen(p, "w"));
  }
  int B = GLOB_BRACE;
  show("*.{list,conf}", B);
  show("{x,y}{1,2}", B);
  show("{x{1,2},y*}", B);
  show("{sub/,}*.conf", B);
  show("{a,b,q}.conf", B);
  show("{q,r}.conf", B);
  show("{q,r}.conf", B | GLOB_NOCHECK);
  show("{q,r}.conf", B | GLOB_NOMAGIC);
  show("{q,*}.none", B | GLOB_NOMAGIC);
  show("\\{z}", B);
  show("{e\\,f,x1}", B);
  show("{x1", B);
  show("{x1}", B);
  show("{,x}1", B);
  show("{sub,*.conf}", B | GLOB_MARK);
  {
    glob_t g; memset(&g, 0, sizeof g); g.gl_offs = 2;
    snprintf(p, sizeof p, "%s/x{2,1}", dir);
    int r1 = glob(p, B | GLOB_DOOFFS, NULL, &g);
    snprintf(p, sizeof p, "%s/{d,c}.list", dir);
    int r2 = glob(p, B | GLOB_DOOFFS | GLOB_APPEND, NULL, &g);
    printf("append %d %d %zu %d %d:", r1, r2, g.gl_pathc, g.gl_pathv[0] == NULL, g.gl_pathv[1] == NULL);
    for (size_t i = 0; i < g.gl_pathc; i++) printf(" %s", g.gl_pathv[2 + i] + strlen(dir) + 1);
    printf(" %d\n", g.gl_pathv[2 + g.gl_pathc] == NULL);
    globfree(&g);
  }
  for (size_t i = sizeof files / sizeof *files; i-- > 0; ) { snprintf(p, sizeof p, "%s/%s", dir, files[i]); remove(p); }
  snprintf(p, sizeof p, "%s/sub", dir); rmdir(p); rmdir(dir);
  return 0;
}
