/* setvbuf/setbuf/setlinebuf on a stream fopen made: what has reached the FILE
   is read back through a second descriptor after each step, so the answer is
   what another process would see. _IOLBF writes up to the last newline and
   keeps the rest; _IOFBF keeps everything until fflush/fclose; setbuf(f, NULL)
   and _IONBF write through. Same answers as glibc, line for line.
   Usage: prog DIR (a writable directory).
   feature-c-crtl-stdio-buffering-and-setvbuf */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

static char path[512];

static int on_disk(void) {
  char b[256];
  int fd = open(path, O_RDONLY), n, t = 0;
  if (fd < 0) return -1;
  while ((n = (int)read(fd, b, sizeof b)) > 0) t += n;
  close(fd);
  return t;
}

int main(int argc, char **argv) {
  FILE *f;
  static char ubuf[64];
  if (argc < 2) return 2;
  snprintf(path, sizeof path, "%s/setvbuf-modes.txt", argv[1]);

  f = fopen(path, "w");
  printf("lbf rc %d\n", setvbuf(f, NULL, _IOLBF, 0));
  fputs("ab", f);       printf("lbf no newline %d\n", on_disk());
  fputs("c\nde", f);    printf("lbf to the newline %d\n", on_disk());
  fputs("f\ng\nh", f);  printf("lbf to the last newline %d\n", on_disk());
  fclose(f);            printf("lbf closed %d\n", on_disk());

  f = fopen(path, "w");
  printf("fbf rc %d\n", setvbuf(f, NULL, _IOFBF, 0));
  fputs("one\ntwo\n", f); printf("fbf pending %d\n", on_disk());
  fflush(f);              printf("fbf flushed %d\n", on_disk());
  fclose(f);

  /* a caller buffer: only the answer is compared. glibc writes through a
     64-byte one even without a newline; C says the buffer "may be used". */
  f = fopen(path, "w");
  printf("fbf caller buffer rc %d\n", setvbuf(f, ubuf, _IOFBF, sizeof ubuf));
  fclose(f);

  f = fopen(path, "w");
  setbuf(f, NULL);
  fputs("xyz", f);      printf("setbuf NULL %d\n", on_disk());
  fclose(f);

  f = fopen(path, "w");
  setlinebuf(f);
  fputs("p\nq", f);     printf("setlinebuf %d\n", on_disk());
  fclose(f);

  f = fopen(path, "w");
  printf("bad mode %d\n", setvbuf(f, NULL, 77, 0) != 0);
  fclose(f);
  unlink(path);
  return 0;
}
