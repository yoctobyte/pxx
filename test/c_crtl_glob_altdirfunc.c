/* GLOB_ALTDIRFUNC: glob() reads directories and stats through the caller's
   gl_opendir/gl_readdir/gl_closedir/gl_lstat/gl_stat (systemd's glob-util
   drops "." and ".." in its readdir hook). Without the flag the hooks are
   not called. */
#define _GNU_SOURCE 1
#include <glob.h>
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static int nopen, nread, nclose, nstat, nlstat;
static void *my_opendir(const char *p) { nopen++; return opendir(p); }
static struct dirent *my_readdir(void *d) {
  struct dirent *e;
  nread++;
  while ((e = readdir(d)) && (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))) ;
  return e;
}
static void my_closedir(void *d) { nclose++; closedir(d); }
static int my_lstat(const char *p, struct stat *st) { nlstat++; return lstat(p, st); }
static int my_stat(const char *p, struct stat *st) { nstat++; return stat(p, st); }
int main(void) {
  char dir[] = "/tmp/pxx-glob-XXXXXX", path[256];
  if (!mkdtemp(dir)) return 1;
  const char *names[] = { "a.conf", "b.conf", ".hidden", "sub" };
  for (int i = 0; i < 4; i++) {
    snprintf(path, sizeof path, "%s/%s", dir, names[i]);
    if (i == 3) mkdir(path, 0755); else fclose(fopen(path, "w"));
  }
  glob_t g; memset(&g, 0, sizeof g);
  g.gl_opendir = my_opendir; g.gl_readdir = my_readdir; g.gl_closedir = my_closedir;
  g.gl_lstat = my_lstat; g.gl_stat = my_stat;
  snprintf(path, sizeof path, "%s/.*", dir);
  int r = glob(path, GLOB_ALTDIRFUNC | GLOB_NOSORT, NULL, &g);
  printf("dots %d %zu %d %d\n", r, g.gl_pathc, nopen, nclose);
  globfree(&g);
  snprintf(path, sizeof path, "%s/*", dir);
  r = glob(path, GLOB_ALTDIRFUNC | GLOB_MARK, NULL, &g);
  printf("star %d %zu", r, g.gl_pathc);
  for (size_t i = 0; i < g.gl_pathc; i++) printf(" %s", g.gl_pathv[i] + strlen(dir) + 1);
  printf(" | %d %d %d\n", nopen, nclose, nstat > 0);
  globfree(&g);
  int before = nopen;
  snprintf(path, sizeof path, "%s/*.conf", dir);
  r = glob(path, 0, NULL, &g);
  printf("plain %d %zu %d\n", r, g.gl_pathc, nopen == before);
  globfree(&g);
  for (int i = 0; i < 4; i++) { snprintf(path, sizeof path, "%s/%s", dir, names[i]); remove(path); }
  rmdir(dir);
  return 0;
}
