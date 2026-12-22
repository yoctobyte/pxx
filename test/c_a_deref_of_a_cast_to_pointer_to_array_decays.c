/* *(char (*)[2]) "y" and *(c ? pa : pb): a pointer to an array, from a cast
   of a string literal or a conditional, decays when dereferenced; it was
   loaded (a segfault). bug-c-deref-of-conditional-pointer-to-array-does-not-decay */
#include <stdio.h>
int main (int argc, char **argv) {
  char (*pa)[3] = (char (*)[3]) "ab";
  char (*pb)[3] = (char (*)[3]) "cd";
  printf ("%s\n", (char *) (*(argc > 5 ? (char (*)[2]) "x" : (char (*)[2]) "y")));
  printf ("%s %s\n", *(argc > 5 ? pa : pb), *(argc < 5 ? pa : pb));
  char *q = *(argc > 5 ? pa : pb);
  printf ("%s %d\n", q, (int) sizeof (*(argc > 5 ? pa : pb)));
  return 0;
}
