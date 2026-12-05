/* `sizeof "literal"` inside a braced initializer is an integer constant, not
   a string element. gnulib's regcomp.c builds its error-message index that
   way; pxx sent the whole list to the pointer-array path, made it ONE element
   of 0, and regerror aborted on every code but 0 (GRUB's `regexp`). */
#include <stdio.h>
#include <stddef.h>
#define A 0
#define B (A + sizeof "Success")
#define C (B + sizeof "No match")
static const size_t idx[] = { A, B, C, sizeof ("x") };
int main(void)
{
  printf("%zu %zu %zu %zu %zu\n", sizeof idx / sizeof idx[0], idx[0], idx[1], idx[2], idx[3]);
  return 0;
}
