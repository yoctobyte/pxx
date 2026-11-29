/* A struct-array initialiser where a member is the address of a compound
   literal and more members follow (i915's power-well tables):
   `{ .instances = &(const struct il){ .count = 1 }, .ops = &ops_x }`.
   The count pass stopped at the literal's closing brace ("expected C
   expression" at .ops), and the literal's own walk overwrote the outer
   element's init path (the program crashed).
   bug-c-a-compound-literal-address-in-a-struct-array-initialiser-breaks-the-next-field.
   This checks the members AROUND the literal, not the literal's contents:
   a file-scope compound literal still lives in main's frame when hosted, a
   separate open bug (bug-c-a-file-scope-compound-literal-in-an-initialiser-
   lives-in-mains-frame). Expected output is gcc's. */
#include <stdio.h>
struct inst { const char *name; int id; };
struct il { const struct inst *list; unsigned char count; };
struct desc { const struct il *instances; const int *ops; int flag; };
static const int ops_x = 42, ops_y = 43;
static const struct desc wells[] = {
  { .instances = &(const struct il){ .count = 1 }, .ops = &ops_x, .flag = 5 },
  { .ops = &ops_y, .flag = 6 },
  { .instances = &(const struct il){ .list = (const struct inst[]){ { "a", 1 }, { "b", 2 } }, .count = 2 },
    .ops = &ops_x, .flag = 7 },
};
int main(void) {
  printf("%d\n", (int)(sizeof wells / sizeof wells[0]));
  for (int i = 0; i < 3; i++)
    printf("%d %d %d\n", wells[i].instances != 0, *wells[i].ops, wells[i].flag);
  return 0;
}
