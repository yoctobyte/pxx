/* Built by gcc -m32: takes the va_list pxx made
   (c_i386_va_list_is_a_char_pointer.c). */
#include <stdarg.h>
#include <stdio.h>

int gcc_format(char *out, const char *fmt, va_list ap)
{
    return vsprintf(out, fmt, ap);
}
