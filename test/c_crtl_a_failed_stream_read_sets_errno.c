/* A stream read that fails sets errno, as read() does, and the error flag,
   not the end-of-file flag. An empty O_NONBLOCK pipe makes read() fail with
   EAGAIN; then a buffered fread, an unbuffered fread and an unbuffered
   fgetc are tried. Prints, per try: what it returned, ferror, feof, and
   whether errno is EAGAIN. Each case then gets one byte that does arrive.
   bug-c-crtl-fread-leaves-errno-unset-when-read-fails */
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

static void show(const char *what, long got, FILE *f) {
  int e = errno == EAGAIN;
  printf("%s %ld %d %d %d\n", what, got, ferror(f) != 0, feof(f) != 0, e);
}

int main(void) {
  int p[2], c;
  char buf[32];
  size_t n;
  FILE *f;
  if (pipe(p) != 0) return 1;
  fcntl(p[0], F_SETFL, O_NONBLOCK);
  f = fdopen(p[0], "r");
  errno = 0;
  n = fread(buf, 1, sizeof buf, f);
  show("buffered", (long)n, f);
  clearerr(f);
  setvbuf(f, NULL, _IONBF, 0);
  errno = 0;
  n = fread(buf, 1, sizeof buf, f);
  show("unbuffered", (long)n, f);
  clearerr(f);
  errno = 0;
  c = fgetc(f);
  show("fgetc", (long)c, f);
  clearerr(f);
  if (write(p[1], "Z", 1) != 1) return 1;
  c = fgetc(f);
  printf("then %c\n", c);
  return 0;
}
