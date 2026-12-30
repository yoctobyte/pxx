/* `long long f : 64` fills its unit: nothing to sign-extend */
#include <stdio.h>
typedef unsigned long long ull;
struct B { short m0:13; long long m1:64; };
#define N __attribute__((noinline))
N ull r1(struct B *p) { return p->m1; }
N ull r2(struct B *p) { struct B v = *p; return v.m1; }
N ull s1(struct B *p, ull a) { p->m1 = a; return p->m1; }
N ull s2(struct B *p, ull a) { return (ull)(p->m1 = (int)(a & 0x7fff)); }
N ull s3(struct B *p, ull a) { p->m1 ^= a; return p->m1; }
N ull s4(struct B *p) { p->m1 ^= (ull)p->m0; return p->m1; }
N int c1(struct B *p) { return p->m0 > p->m1; }
N ull sh(struct B *p) { return (ull)(p->m0 >> 1); }
int main(void) { struct B b = {-5, -77}; printf("%llx %llx\n", r1(&b), r2(&b)); printf("%llx\n", s1(&b, 0xfedcba9876543210ull)); printf("%llx\n", s2(&b, 0x12345)); printf("%llx\n", s3(&b, 0xf000000000000001ull)); printf("%llx\n", s4(&b)); printf("%d %llx\n", c1(&b), sh(&b)); printf("%d\n", b.m0); return 0; }
