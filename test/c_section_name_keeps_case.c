/* a section attribute keeps the name's case, so __start_/__stop_ find it
   (systemd's SYSTEMD_BUS_ERROR_MAP) */
#include <stdio.h>
__attribute__((section("MY_SEC"))) __attribute__((used)) const int tab[3] = { 1, 2, 3 };
extern const int __start_MY_SEC[], __stop_MY_SEC[];
int main(void) { printf("%d %d\n", (int) (__stop_MY_SEC - __start_MY_SEC), __start_MY_SEC[2]); return 0; }
