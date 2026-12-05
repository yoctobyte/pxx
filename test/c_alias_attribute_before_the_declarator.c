/* __attribute__((alias)) between the return type and the declarator names the
   DECLARATOR, not the type before it. GRUB loader/i386/linux.c:
   `extern grub_err_t __attribute__((alias("grub_cmd_linux"))) grub_cmd_linux_x86_legacy (...)`.
   pxx bound the alias to `grub_err_t`: two global symbols of that name, and
   the aliases themselves undefined. Also the attribute in front of everything. */
#include <stdio.h>
typedef int ret_t;
static ret_t real_fn(int x) { return x * 3; }
static ret_t real_g(int x) { return x + 100; }
extern ret_t __attribute__((alias("real_fn"))) fn_alias(int x);
extern ret_t __attribute__((alias("real_g"))) g_alias(int x);
__attribute__((alias("real_fn"))) extern ret_t front_alias(int x);
int main(void) { printf("%d %d %d\n", fn_alias(5), g_alias(5), front_alias(2)); return 0; }
