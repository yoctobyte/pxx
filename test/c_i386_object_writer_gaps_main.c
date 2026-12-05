/* the gcc -m32 side of tools/check_i386_obj.sh */
#include <stdio.h>
int alias_fn(int);
extern int alias_var;
int read_big(int);
const char *greet(void);
int big_table[100000];
int main(void)
{
  big_table[99999] = 7;
  printf("%d %d %d %s\n", alias_fn(5), alias_var, read_big(99999), greet());
  return 0;
}
