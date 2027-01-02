/* bug-c-a-char32-t-constant-is-signed */
#include <stdio.h>
#define T(e) _Generic((e), int: 1, unsigned: 2, default: 3)
int main(void) {
  int i = -1; switch (0x1F600) { case U'\U0001F600': puts("smile"); }
  printf("%d %d %d %d\n", -U'a' > 0, i < U'a', T(U'a'), T(U'a' + 1));
  printf("%d %d %d %d\n", U'\xff', U'\0', (int)sizeof(U'a'), -'a' > 0);
  return 0;
}
