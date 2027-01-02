/* each of these is refused, one -D at a time: a reserved name is no licence to be 0 */
typedef int (*F)(void); typedef void *P; struct S { int a; F f; int b[2]; };
#ifdef A
int f(void) { int x = __foo; return x; }
#elif defined B
int g = __foo;
#elif defined C
F t[] = { (F)__foo, 0 };
#elif defined D
P t[] = { __foo, 0 };
#elif defined E1
struct S s = { 1, __foo, { 1, 2 } };
#elif defined G
struct S s = { .b = { __foo, 2 } };
#elif defined H
int f(void) { static F t[2] = { __foo }; return t[0] == 0; }
#elif defined I
int f(int c) { switch (c) { case __foo: return 1; } return 0; }
#elif defined J
enum { A1 = __foo }; 
#elif defined K
int f(void) { return sizeof(__foo); }
#elif defined L
int a[__foo + 1];
#elif defined M
int f(void) { __foo = 3; return 0; }
#elif defined N
int *p = &__foo;
#elif defined O
int f(void) { F t[] = { __foo, 0 }; struct S s = { __foo }; return t[0] != 0; }
#elif defined Q
struct S s = { 1, (F)&__foo };
#elif defined R
P p = (P)__foo;
#else
#include <stdio.h>
int f(void) { puts(__func__); puts(__FUNCTION__); puts(__PRETTY_FUNCTION__); printf("%d %d %s\n", __LINE__, __COUNTER__, __BASE_FILE__); return __INCLUDE_LEVEL__ + __GNUC__ * 0; }
#endif
int main(void) { return 0; }
