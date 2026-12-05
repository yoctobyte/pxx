/* stat and readdir through the HOST glibc on i386 (--system-libs object
   linked by gcc -m32): crtl's struct stat and struct dirent must be what
   glibc writes. They were crtl's own orders: readdir names came back empty
   (d_name at 19 where glibc's readdir writes it at 11) and stat's mode, size
   and inode came from the wrong fields.
   bug-crtl-stat-and-readdir-take-crtl-s-layout-to-i386-glibc */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>

static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

int obj_main(void)
{
  char dir[64], path[128], *names[16];
  int n = 0, i, fd;
  DIR *d;
  struct dirent *e, **list;
  struct stat sb, sl;

  snprintf(dir, sizeof dir, "/tmp/pxx_i386_dirent_%d", (int)getpid());
  if (mkdir(dir, 0755) != 0) return 1;
  snprintf(path, sizeof path, "%s/alpha.txt", dir);
  fd = open(path, O_CREAT | O_WRONLY | O_TRUNC, 0644);
  write(fd, "0123456789", 10);
  close(fd);
  snprintf(path, sizeof path, "%s/beta", dir);
  mkdir(path, 0700);
  snprintf(path, sizeof path, "%s/gamma.lnk", dir);
  symlink("alpha.txt", path);

  d = opendir(dir);
  while ((e = readdir(d)) != NULL && n < 16)
    if (e->d_name[0] != '.') names[n++] = strdup(e->d_name);
  closedir(d);
  qsort(names, n, sizeof names[0], cmp);
  for (i = 0; i < n; i++) printf("readdir %s\n", names[i]);

  n = scandir(dir, &list, NULL, alphasort);
  printf("scandir %d first %s last %s\n", n, list[0]->d_name, list[n - 1]->d_name);

  snprintf(path, sizeof path, "%s/alpha.txt", dir);
  stat(path, &sb);
  printf("stat reg %d size %lld mode %o\n", S_ISREG(sb.st_mode), (long long)sb.st_size, (unsigned)(sb.st_mode & 0777));
  snprintf(path, sizeof path, "%s/beta", dir);
  stat(path, &sb);
  printf("stat dir %d mode %o\n", S_ISDIR(sb.st_mode), (unsigned)(sb.st_mode & 0777));
  snprintf(path, sizeof path, "%s/gamma.lnk", dir);
  lstat(path, &sl);
  stat(path, &sb);
  printf("lstat link %d stat reg %d size %lld\n", S_ISLNK(sl.st_mode), S_ISREG(sb.st_mode), (long long)sb.st_size);
  snprintf(path, sizeof path, "%s/alpha.txt", dir);
  fd = open(path, O_RDONLY);
  fstat(fd, &sl);
  printf("fstat same inode %d nlink %d\n", sl.st_ino == sb.st_ino, (int)sl.st_nlink);
  close(fd);

  unlink(path);
  snprintf(path, sizeof path, "%s/gamma.lnk", dir);
  unlink(path);
  snprintf(path, sizeof path, "%s/beta", dir);
  rmdir(path);
  rmdir(dir);
  return 0;
}

#ifndef PXX_OBJ_ONLY
int main(void) { return obj_main(); }
#endif
