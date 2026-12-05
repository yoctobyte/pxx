/* program_invocation_name/_short_name in a program linked from pxx OBJECTS:
 * the init thunk now fills them from argv[0] (__pxx_set_main_args), as glibc
 * and pxx's own entry stub do. They were NULL: util-linux sfdisk --version
 * printed "(null) from util-linux". Second object: _b.c. */
#include <stdio.h>
#include <errno.h>
extern void show(void);
int main(void) { printf("main: %s | %s\n", program_invocation_short_name, program_invocation_name ? "set" : "NULL"); show(); return 0; }
