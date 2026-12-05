/* An external routine's ADDRESS taken as a value in an i386 object
   (--emit-obj): the load must reach the GOT slot through a PC anchor like the
   external call does, not `mov eax,[abs32]`. The absolute form left an
   R_386_32 in .text, so gcc linked a DT_TEXTREL PIE, and binutils 2.46
   crashed linking MicroPython's i386 port, whose vfs_posix.c passes chdir,
   rmdir and unlink as values.
   bug-a-i386-object-loads-an-external-routine-address-absolutely */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int via(int (*f)(const char *, const char *), const char *a, const char *b)
{
  return f(a, b);
}

typedef size_t (*lenfn)(const char *);
lenfn pick_len(void) { return strlen; }

int obj_main(void)
{
  int (*q)(const char *, const char *) = strcmp;
  printf("strcmp via pointer %d %d\n", via(strcmp, "a", "a"), q("a", "b") < 0);
  printf("strlen via pointer %d\n", (int)pick_len()("hello"));
  printf("same address %d\n", pick_len() == strlen);
  return 0;
}

#ifndef PXX_OBJ_ONLY
int main(void) { return obj_main(); }
#endif
