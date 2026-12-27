/* __attribute__((section(".init.text"))) on a function (Linux's __init) puts
   its code in that section under --function-sections, as gcc does. It went
   to .text.<name>, and modpost refused the reference from .text to
   .init.data (lib/vsprintf.c's hash_pointers_mode_parse). The row reads the
   section of each function and runs the program, linked by gcc and by
   pxx --link. */
#include <stdio.h>

static int mode __attribute__((section(".init.data"))) = 3;

static int __attribute__((section(".init.text"), noinline)) parse(const char *s)
{
    mode = s[0] - '0';
    return 0;
}

int __attribute__((section(".init.text"))) setup(void)
{
    parse("7");
    return mode;
}

int plain(void) { return 2; }

int main(void)
{
    printf("%d %d\n", setup(), plain());
    return 0;
}
