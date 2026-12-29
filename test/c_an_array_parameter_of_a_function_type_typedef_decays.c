/* An array parameter in a FUNCTION-TYPE typedef (`typedef int (fn)(...)`,
   called through `fn *`) is a pointer, as in a function-pointer typedef:
   C 6.7.6.3p7. pxx kept the array typedef's type there, so a va_list (an
   array of one struct on x86-64) went by value, 24 bytes on the stack,
   and the callee took its first word for the pointer: ntfs-3g's log
   handler crashed vfprintf on its first line.
   bug-c-an-array-parameter-of-a-function-type-typedef-does-not-decay */
#include <stdarg.h>
#include <stdio.h>

struct pt { int x, y; long z; };
typedef struct pt one_pt[1];

typedef int (pick_fn)(int base, one_pt p, int tail);
typedef int (rows_fn)(int n, int r[], int scale);
typedef int (say_fn)(char *out, int n, const char *f1, const char *f2, int a, int b, const char *fmt, va_list ap);

static int pick(int base, one_pt p, int tail) { return base + p[0].x + p[0].y + (int)p[0].z + tail; }
static int rows(int n, int r[], int scale) { int s = 0, i; for (i = 0; i < n; i++) s += r[i]; return s * scale; }
static int say(char *out, int n, const char *f1, const char *f2, int a, int b, const char *fmt, va_list ap)
{
    (void)f1; (void)f2;
    return vsnprintf(out, (size_t)n, fmt, ap) + a + b;
}

static pick_fn *p_pick = pick;
static rows_fn *p_rows = rows;
static say_fn *p_say = say;

static int log_line(char *out, int n, const char *fmt, ...)
{
    va_list ap;
    int r;
    va_start(ap, fmt);
    r = p_say(out, n, "a", "b", 0, 0, fmt, ap);
    va_end(ap);
    return r;
}

int main(void)
{
    one_pt q = { { 1, 2, 30 } };
    int r[3] = { 4, 5, 6 };
    char buf[64];
    int len = log_line(buf, (int)sizeof buf, "%s=%d/%ld", "level", 7, 99L);
    printf("%d %d %d [%s]\n", p_pick(10, q, 100), p_rows(3, r, 2), len, buf);
    return 0;
}
