/* malloc, calloc and realloc return NULL with errno ENOMEM for a request the
   heap cannot meet, and the program carries on: they used to end it ("pxx:
   out of memory (heap arena mmap failed)"), and malloc(SIZE_MAX) handed out
   8 bytes. A C++ operator new relies on the NULL to throw std::bad_alloc.
   Compared against gcc. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>

int main(void)
{
  char *small = malloc(32), *r;
  void *p;
  strcpy(small, "survives");

  errno = 0;
  p = malloc(SIZE_MAX);
  printf("SIZE_MAX: %s %s\n", p ? "block" : "NULL", errno == ENOMEM ? "ENOMEM" : "?");
  errno = 0;
  p = malloc(SIZE_MAX / 4);
  printf("SIZE_MAX/4: %s %s\n", p ? "block" : "NULL", errno == ENOMEM ? "ENOMEM" : "?");
  errno = 0;
  p = calloc(SIZE_MAX / 8, 8);
  printf("calloc huge: %s %s\n", p ? "block" : "NULL", errno == ENOMEM ? "ENOMEM" : "?");
  errno = 0;
  p = calloc(SIZE_MAX / 2, 4);
  printf("calloc overflow: %s %s\n", p ? "block" : "NULL", errno == ENOMEM ? "ENOMEM" : "?");
  errno = 0;
  r = realloc(small, SIZE_MAX / 4);
  printf("realloc huge: %s %s, old block: %s\n", r ? "block" : "NULL",
         errno == ENOMEM ? "ENOMEM" : "?", small);

  /* the heap still works after the refusals */
  r = realloc(small, 4096);
  printf("realloc 4096: %s\n", r);
  p = malloc(100000);
  memset(p, 1, 100000);
  printf("malloc 100000: %d\n", ((unsigned char *)p)[99999]);
  free(p);
  free(r);
  return 0;
}
