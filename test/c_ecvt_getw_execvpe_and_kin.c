#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/wait.h>
int main(void) {
  double v[] = { 0, 1, -1.5, 3.14159265, 0.00123, 432.25, 123456789.125, 1e20, 0.5, 0.0625, 8.125, 1e-10, -0.0 };
  int n[] = { 1, 3, 6, 12 }, d, s;
  for (unsigned i = 0; i < sizeof v / sizeof *v; i++)
    for (unsigned j = 0; j < 4; j++) {
      char *p = ecvt(v[i], n[j], &d, &s);
      printf("%s %d %d | ", p, d, s);
      p = fcvt(v[i], n[j], &d, &s);
      printf("%s %d %d\n", p, d, s);
    }
  printf("%g %g %g %g\n", scalb(1.5, 4), scalb(1, -3), scalb(0, INFINITY) != scalb(0, INFINITY) ? 1.0 : 0.0, scalb(2, -INFINITY));
  FILE *f = tmpfile(); static char buf[300]; setbuffer(f, buf, sizeof buf);
  putw(0x01020304, f); putw(-7, f); rewind(f);
  int a = getw(f), b = getw(f), c = getw(f); printf("%x %d %d %d\n", a, b, c, feof(f) != 0);
  printf("%s %d %d %d\n", ctermid(NULL), dysize(1900), dysize(2000), dysize(2023));
  char w1[4096], w2[4096]; printf("%d\n", strcmp(getwd(w1), getcwd(w2, sizeof w2)));
  char *av[] = { "sh", "-c", "echo $ONLY ${HOME:-none}", 0 }, *ev[] = { "ONLY=this", 0 };
  fflush(stdout); pid_t p = fork(); if (!p) { execvpe("sh", av, ev); _exit(9); } waitpid(p, &s, 0);
  printf("%d\n", WEXITSTATUS(s)); return 0;
}
