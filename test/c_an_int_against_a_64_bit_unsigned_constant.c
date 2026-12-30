/* riscv32 did an unsigned 64-bit compare or division of an int and a small
   constant as a signed 32-bit one; the division on xtensa too.
   bug-c-riscv32-an-int-against-an-unsigned-64-bit-constant-is-signed */
#include <stdio.h>
typedef unsigned long long U; typedef long long L;
#define N __attribute__((noinline)) static
N unsigned g1(int a) { return a / (U)38; }
N unsigned g2(int a) { return a % (U)38; }
N unsigned g3(int a, int b) { return (U)a / b; }
N unsigned g4(short a) { return (U)a % 7; }
N int g5(int a) { return a < (U)38; }
N int g6(int a) { return a > (U)38; }
N int g7(int a) { return a <= (U)38; }
N int g8(int a, int b) { return (U)a < (U)b; }
N int g9(int a, int b) { return (U)a < b; }
N int h1(signed char a) { return a > 5ull; }
N int h2(int a) { if (a > 5ull) return 1; return 0; }
N int h3(int a) { return a > 5ull ? 7 : 8; }
N int h4(int a) { return a == (U)-3; }
N int h5(unsigned a) { return a > 5ll; }
N int h6(unsigned a) { return a > -5ll; }
N int h7(int a) { return a > (U)0x80000000u; }
N int h8(int a) { return a > (U)0xffffffffu; }
N int h9(int a) { return a >= 0x100000000ull; }
N unsigned i1(int a) { return a / 5ull * 3 >> 2; }
N int i2(int a) { return a > sizeof(int); }
N unsigned short i3(int a) { return a / (U)3; }
N int w_e1(int a, U b) { if (a >= b >> 33) return 1; return 0; }
N int w_e2(int a, U b) { if (a >= b >> 1) return 1; return 0; }
N int w_e3(int a, U b) { if (a >= b) return 1; return 0; }
N int w_e4(int a, U b) { return a >= b ? 1 : 0; }
N int w_e5(int a, U b) { return a >= b >> 33; }
N int w_e6(int a, U b) { if (a < b) return 1; return 0; }
N int w_e7(L a, U b) { if (a >= b) return 1; return 0; }
N int w_e8(U a, U b) { if (a >= b) return 1; return 0; }
N int w_e9(int a, U b) { if (b <= a) return 1; return 0; }
N int w_f1(int a, U b) { while (a > b) return 1; return 0; }
N int w_f2(short a) { U v = 38; return a >= v >> 1; }
N int w_f3(void) { U v = 38; short a = -3; return a >= v >> 1; }
N int w_f4(void) { U v = 38; short a = -3; return a >= v; }
N int w_f5(void) { U v = 38; int a = -3; return v < a; }
N int w_f6(void) { U v = 38; L a = -3; return v < a; }
static void more(void) { printf("%d%d%d%d%d%d%d%d%d%d %d%d%d%d%d\n", w_e1(-3, 38), w_e2(-3, 38), w_e3(-3, 38), w_e4(-3, 38), w_e5(-3, 38), w_e6(-3, 38), w_e7(-3, 38), w_e8(-3, 38), w_e9(-3, 38), w_f1(-3, 38), w_f2(-3), w_f3(), w_f4(), w_f5(), w_f6()); }
int main(void) { int i; for (i = -3; i < 60; i += 21) printf("%u %u %u %u %d%d%d%d%d%d%d%d%d %d%d%d%d%d %u %d %u\n", g1(i), g2(i), g3(i, -2), g4(i), g5(i), g6(i), g7(i), g8(i, 5), g9(i, -5), h1(i), h2(i), h3(i), h4(i), h5(i), h6(i), h7(i), h8(i), h9(i), i1(i), i2(i), i3(i)); more(); return 0; }
