/* Code that forward-declares FILE and DIR without <stdio.h> or <dirent.h>
   uses the libc's internal tags, as systemd's basic-forward.h does. glibc and
   musl both name them struct _IO_FILE and struct __dirstream; pxx's crtl must
   too, or its own stdio.c and dirent.c see an incomplete FILE and DIR.
   <stdlib.h> and <unistd.h> come first, as in systemd: they pull crtl
   sources in before the forward declarations. */
#include <stdlib.h>
#include <unistd.h>
typedef struct _IO_FILE FILE;
typedef struct __dirstream DIR;
int count_entries(DIR *d);
int first_char(FILE *f);

#include <stdio.h>
#include <dirent.h>
#include <string.h>

int first_char(FILE *f) { return fgetc(f); }
int count_entries(DIR *d) {
  int n = 0; struct dirent *e;
  while ((e = readdir(d)) != NULL)
    if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) n++;
  return n;
}
int main(void) {
  char buf[] = "pxx";
  FILE *f = fmemopen(buf, 3, "r");
  DIR *d = opendir("/");
  printf("%c %d\n", first_char(f), count_entries(d));
  fclose(f); closedir(d);
  return 0;
}
