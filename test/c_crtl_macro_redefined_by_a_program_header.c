/* crtl's <sys/stat.h> includes <linux/stat.h> under _GNU_SOURCE, and the
   program's -I dir has its own linux/stat.h (systemd's uapi copy) that
   repeats S_IFMT and S_ISDIR. That repeat used to make them the program's
   macros, hidden from every crtl impl pulled later, so crtl's glob.c, pulled
   by <glob.h>, failed with `call to undeclared function: S_ISDIR`. A
   redefinition of a live macro is the same macro (C 6.10.3p2) and stays
   crtl's. Built with -Itest/c_crtl_macro_redef_inc. */
#define _GNU_SOURCE 1
#include <sys/stat.h>
#include <glob.h>
#include <stdio.h>
int main(void) {
  glob_t g;
  struct stat st;
  int rc = glob("/et?", 0, NULL, &g);
  printf("%d %d %s\n", rc, (int)g.gl_pathc, rc == 0 ? g.gl_pathv[0] : "-");
  if (rc == 0) globfree(&g);
  int src = stat("/", &st);   /* before the printf: argument order is unspecified */
  printf("%d %d\n", src, S_ISDIR(st.st_mode) ? 1 : 0);
  return 0;
}
