/* C translation phase 2 deletes every backslash-newline before phase 3 forms
   tokens, so a splice inside an identifier, a number, a string or a character
   constant joins it, and a // comment continues onto the next line.
   bug-c-backslash-newline-inside-a-token-splits-it; gcc is the oracle. */
int printf(const char *, ...);

#define JOINED a\
b
#define TWO(x, y) ((x) * 10 + (y))

static int ma\
in_helper(void) { return 7; }

int ma\
in(void)
{
    int a\
b = 3;
    const char *s = "he\
llo";
    char c = 'x\
';
    int n = __LI\
NE__;
    int big = 12\
34;
    int after = __LINE__;
    int k = 1; // this comment continues \
    k = 99;
    int m = TWO(__LINE__ - 30,
                __LI\
NE__ - 30);
    printf("%d %s %c %d %d %d %d %d %d %d\n", a\
b, s, c, n, big, after, k, JOINED, main_helper(), m);
    return 0;
}
