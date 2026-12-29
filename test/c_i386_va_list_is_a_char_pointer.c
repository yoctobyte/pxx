/* i386: va_list is gcc's `char *`, the address of the next argument word.
   va_start, va_arg (int, long long, double, a struct, a pointer), va_copy,
   and a list handed to a function gcc compiled
   (c_i386_va_list_is_a_char_pointer_gcc.c, which calls glibc's vsprintf).
   Linked with gcc -m32. */
#include <stdarg.h>
#include <stdio.h>

struct trio { int whole; short part; char tag; };

int gcc_format(char *out, const char *fmt, va_list ap);

static int weave(int n, ...)
{
    va_list ap, again;
    int total = 0, i;
    va_start(ap, n);
    va_copy(again, ap);
    for (i = 0; i < n; i++)
        total += va_arg(ap, int);
    for (i = 0; i < n; i++)
        total += 100 * va_arg(again, int);
    va_end(again);
    va_end(ap);
    return total;
}

static void assorted(const char *label, ...)
{
    va_list ap;
    long long big;
    double frac;
    struct trio t;
    const char *word;
    int tail;
    va_start(ap, label);
    big = va_arg(ap, long long);
    frac = va_arg(ap, double);
    t = va_arg(ap, struct trio);
    word = va_arg(ap, const char *);
    tail = va_arg(ap, int);
    va_end(ap);
    printf("%s %lld %.3f %d %d %d %s %d\n", label, big, frac, t.whole, t.part, t.tag, word, tail);
}

static int through_gcc(char *out, const char *fmt, ...)
{
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = gcc_format(out, fmt, ap);
    va_end(ap);
    return n;
}

int main(void)
{
    struct trio t = { 31, -4, 6 };
    char buf[80];
    int n;
    printf("%d %d\n", (int)sizeof(va_list), weave(4, 3, 1, 4, 1));
    assorted("mix", 9876543210LL, 0.125, t, "word", -17);
    n = through_gcc(buf, "%d|%s|%04x|%lld", 12, "gcc", 0xbe, -5LL);
    printf("%s %d\n", buf, n);
    return 0;
}
