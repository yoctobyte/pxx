/* structs by value between separately compiled C objects: every size class,
   the 8-aligned ones, the split between registers and stack, _Complex, results
   in registers and in memory, function pointers and variadics */
#include <stdarg.h>
#if defined(__clang__) || defined(OTHERSIDE)
extern int printf(const char *, ...);
#else
#include <stdio.h>
#endif
struct C3 { signed char c[3]; }; struct S1 { short a; }; struct S3 { short a, b, c; }; struct I2 { int a, b; }; struct I3 { int a, b, c; };
struct I4 { int a, b, c, d; }; struct LL { long long v; }; struct D2 { double a, b; }; struct FI { float f; int i; }; struct B { int a[30]; };
struct P { char t; int v; } __attribute__((packed)); union U { double d; int i[2]; char c; }; struct N { struct C3 x; signed char g; struct S1 s; };
struct C3 rc3(struct C3 a, int k); struct S3 rs3(struct S3 a, struct S1 b); struct I2 ri2(struct I2 a, struct LL b); struct I3 ri3(int k, struct I3 a);
struct I4 ri4(struct I4 a, struct I4 b); struct D2 rd2(int k, struct D2 a, struct FI b); struct B rb(struct B a, struct C3 b); struct P rp(struct P a, char k);
union U ru(int k, union U a); struct LL rll(int a, struct LL b, struct I3 c, struct LL d, int e);
int many(char a, struct I2 b, char c, struct I3 d, struct LL e, short f, struct C3 g, struct B h, struct S1 i, double j, struct I4 k);
_Complex float cf(int k, _Complex float a, int j); _Complex double cd(int a, int b, int c, _Complex double d, int e);
int va(int n, struct I3 a, ...); struct I3 vr(struct LL a, int n, ...); struct C3 v3(int n, ...);
