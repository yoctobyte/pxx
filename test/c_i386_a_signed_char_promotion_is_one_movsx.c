/* i386: a plain or signed char, or a short, promoted or cast to a wider
   signed type is one movsx (movsbl/movswl), where the frontend's
   ((x & 0xff) ^ 0x80) - 0x80 was an and, a xor and a sub, with a zero high
   word on top. Boundary values each way, a cast from int and from a 64-bit
   value, a 64-bit result, comparisons, and unsigned char/short next to them
   (they stay zero-extended). Values are gcc -m32's. */
#include <stdio.h>

static const char text[] = "Az\x80\xff\x7f";
static signed char sc[4] = {-128, -1, 0, 127};
static short ss[4] = {-32768, -1, 0, 32767};
static unsigned char uc[2] = {0x80, 0xff};
static unsigned short us[2] = {0x8000, 0xffff};

static int sum_text(const char *s)
{
    int t = 0;
    while (*s)
        t = t * 3 + *s++;      /* plain char: signed on i386 */
    return t;
}

static long long wide(signed char c) { return (long long)c * 1000000007LL; }

int main(void)
{
    int i, x = 0x1234ff80;
    long long y = 0x7fffffff80008001LL;
    printf("%d %d %d %d\n", text[0], text[2], text[3], text[4]);
    printf("%d\n", sum_text(text));
    for (i = 0; i < 4; i++)
        printf("%d %d ", sc[i], ss[i]);
    printf("\n%d %d %d %d\n", (signed char)x, (short)x, (signed char)y, (short)y);
    printf("%lld %lld\n", wide(sc[0]), wide((signed char)200));
    printf("%d %d %d %d\n", uc[0], uc[1], us[0], us[1]);
    printf("%d %d\n", text[2] < 0, (char)x == -128);
    return 0;
}
