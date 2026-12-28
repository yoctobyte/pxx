/* -ffreestanding: __builtin_isdigit and the other ctype builtins are bodies
   of the object itself, not calls of a library isdigit. Linux's ctype.h
   uses them once __has_builtin says yes, and vmlinux has no isdigit
   (boot attempt 30). The values are the C locale's; gcc builds this same
   file against glibc's functions, and both print the same sums. */
extern int printf(const char *, ...);

#if !__has_builtin(__builtin_isdigit)
#error "__builtin_isdigit should be known"
#endif

int main(void)
{
    unsigned long sum = 0, conv = 0;
    int c;
    for (c = 0; c < 256; c++)
    {
        unsigned m = 0;
        m |= (__builtin_isdigit(c) != 0) << 0;
        m |= (__builtin_isalpha(c) != 0) << 1;
        m |= (__builtin_isupper(c) != 0) << 2;
        m |= (__builtin_islower(c) != 0) << 3;
        m |= (__builtin_isalnum(c) != 0) << 4;
        m |= (__builtin_isxdigit(c) != 0) << 5;
        m |= (__builtin_isspace(c) != 0) << 6;
        m |= (__builtin_isblank(c) != 0) << 7;
        m |= (__builtin_isprint(c) != 0) << 8;
        m |= (__builtin_isgraph(c) != 0) << 9;
        m |= (__builtin_iscntrl(c) != 0) << 10;
        m |= (__builtin_ispunct(c) != 0) << 11;
        sum = sum * 31 + m;
        conv = conv * 7 + (unsigned)__builtin_toupper(c) * 3 + (unsigned)__builtin_tolower(c);
    }
    printf("%lx %lx\n", sum, conv);
    return 0;
}
