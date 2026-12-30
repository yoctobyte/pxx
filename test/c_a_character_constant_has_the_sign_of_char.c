/* '\xff' was 255 on x86, where char is signed: `*p == '\xff'`, a switch on
   such a char and `#if '\xff' < 0` all went wrong. aarch64 and riscv32 have an
   unsigned char and are compared with gcc -funsigned-char.
   bug-c-a-character-constant-above-7f-is-positive */
#include <stdio.h>
#include <string.h>
#define N __attribute__((noinline)) static
N int a1(char *p) { return *p == '\xff'; }
N int a2(char p) { return p == '\xff'; }
N int a3(int p) { return p == '\xff'; }
N int a4(char *p) { return p[0] == '\377'; }
N int a5(char *p) { return *p == -1; }
N int a6(char *p) { return *p == (char)0xff; }
N int a7(char *p) { return *p < 0; }
N int a8(char *p) { return *p == '\x80'; }
N int a9(char *p) { switch (*p) { case '\xff': return 1; case '\x80': return 2; } return 0; }
N int b1(char *p) { return *p++ == '\xfe' && *p == '\x01'; }
N int b2(char *p) { return *p != '\xff'; }
N int b3(char *p) { return *p >= '\xf0'; }
N int b4(signed char *p) { return *p == '\xff'; }
N int b5(unsigned char *p) { return *p == '\xff'; }
struct S { char c; char a[3]; } s = { '\xff', "\x80\xff" };
N int b6(struct S *q) { return (q->c == '\xff') + 2 * (q->a[1] == '\xff') + 4 * (q->a[0] == '\x80'); }
N int b7(char *a, char *b) { return *a == *b; }
N int b8(char *p) { char c = *p; return c == '\xff'; }
N int b9(char *p) { return '\xff' == *p; }
N int c1(char *p) { return "\xff"[0] == *p; }
N int c2(char *p) { return (*p == '\xff') ? '\xff' : 'a'; }
char g = '\xff'; static const char t[] = { '\x90', '\xff', 0 };
#if '\xff' < 0 && '\377' == -1 && L'\xff' == 255
int pp1 = 1;
#else
int pp1 = 0;
#endif
const unsigned char ut[] = { '\xff', '\x80', 'a' }; enum { EE = '\xfe' }; int cs = '\xf0'; _Static_assert('\xff' == (char)255, "c");
static void more(void) { printf("%d %d %d %d %d %d %d\n", pp1, ut[0], ut[1], EE, cs, L'\xff', (unsigned char)'\xff'); }
int main(void) { char *f = "\xff"; char e[] = "\x80"; char d[] = "\xfe\x01";
 printf("%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d\n", a1(f), a2('\xff'), a3(-1), a4(f), a5(f), a6(f), a7(f), a8(e), a9(f), a9(e), b1(d), b2(f), b3(f), b4((void *)f), b5((void *)f), b6(&s), b7(f, &g), b8(f), b9(f), c1(f), c2(f) < 0);
 printf("%d %d %d %d %d %d %d\n", '\xff', '\377', g, t[0], t[1] == '\xff', (int)sizeof '\xff', '\xff' + 1); printf("%d %d\n", '\xe9' << 4, strchr("a\xff", '\xff') != 0); more(); return 0; }
