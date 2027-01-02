#include <stdio.h>
int real_name(int x) { return x + 1; }
extern int alias_fn(int x) __asm__("real_name");
int real_var = 42;
extern int alias_var __asm__("real_var");
int defd(int x) __asm__("other_sym");
int defd(int x) { return x * 2; }
extern int viaother(int) __asm__("other_sym");
int main(void) { printf("%d %d %d\n", alias_fn(4), alias_var, viaother(5)); alias_var = 7; printf("%d\n", real_var); return 0; }
