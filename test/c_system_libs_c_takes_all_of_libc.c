/* --system-libs=c: time, open and stat come from the host's libc as stdio does.
   bug-c-system-libs-c-takes-some-of-libc-from-crtl */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
int main(void) {
  struct stat st, s2; time_t t = 86400 * 365; struct tm *m = gmtime(&t); char b[64], c[5] = { 0 };
  strftime(b, sizeof b, "%Y-%m-%d", m); puts(b);
  int fd = open("test/c_abi_glibc_oracle.c", O_RDONLY), r = fstat(fd, &st); lseek(fd, 3, SEEK_SET); read(fd, c, 4);
  printf("%d %d %s %d %d\n", r, S_ISREG(st.st_mode) && st.st_size == lseek(fd, 0, SEEK_END), c, time(0) > 1000000, st.st_ino != 0);
  close(fd); r = stat("test", &s2); printf("%d %d\n", r, S_ISDIR(s2.st_mode) != 0);
  DIR *d = opendir("test"); struct dirent *e; int n = 0; while ((e = readdir(d))) if (!strcmp(e->d_name, "c_abi_glibc_oracle.c")) n += e->d_ino == st.st_ino; closedir(d);
  char *p = malloc(10); strcpy(p, "ok"); printf("%d %s %.3f %d\n", n, p, atof("2.5"), getenv("NOT_SET_AT_ALL") == 0); free(p);
  return 0;
}
