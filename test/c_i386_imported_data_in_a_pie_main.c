/* gcc -m32 side of tools/check_i386_pie_imports.sh */
#include <stdio.h>
int use_imports(void);
int main(void)
{
  printf("%d\n", use_imports());
  return 0;
}
