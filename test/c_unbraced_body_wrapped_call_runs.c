/* An unbraced if/else, while, do or for body whose expression is not a bare
   call -- a cast, a binop, an atomic builtin (a cast around its helper call)
   -- runs. It was pruned as an unused value; braces hid it. Found as a lost
   `if (rc != 0) __sync_fetch_and_sub(&pending, 1);` in crtl's setuid
   broadcast. bug-c-an-unbraced-body-that-is-a-wrapped-call-is-pruned */
#include <stdio.h>

static int n;
static volatile int p;
static long f(void) { n++; return 7; }

int main(int argc, char **argv)
{
    int i;
    (void)argv;
    if (argc > 0) (int)f();                printf("cast: %d\n", n);
    if (argc > 0) (void)f();               printf("void: %d\n", n);
    if (argc > 0) f() + 1;                 printf("binop: %d\n", n);
    if (argc > 0) (short)f();              printf("short: %d\n", n);
    if (argc < 0) ; else (int)f();         printf("else: %d\n", n);
    if (argc) if (argc) (int)f();          printf("nested: %d\n", n);
    i = 0; while (i++ < 2) (int)f();       printf("while: %d\n", n);
    i = 0; do (int)f(); while (++i < 2);   printf("do: %d\n", n);
    for (i = 0; i < 2; i++) (char)f();     printf("for: %d\n", n);
    if (argc) lab: (int)f();               printf("label: %d\n", n);
    i = ({ (int)f(); 5; });                printf("stmt-expr: %d %d\n", n, i);
    i = ({ f() + 1; });                    printf("stmt-expr value: %d %d\n", n, i);
    if (argc < 0) goto lab;

    p = 5; if (argc > 0) __sync_fetch_and_sub(&p, 1);  printf("sync sub: %d\n", p);
    p = 5; if (argc > 0) __sync_fetch_and_add(&p, 1);  printf("sync add: %d\n", p);
    p = 5; if (argc > 0) __sync_sub_and_fetch(&p, 1);  printf("sub_and_fetch: %d\n", p);
    p = 5; if (argc > 0) __atomic_fetch_sub(&p, 1, __ATOMIC_SEQ_CST); printf("atomic: %d\n", p);
    p = 5; i = 3; while (i-- > 0) __sync_fetch_and_sub(&p, 1); printf("while sync: %d\n", p);
    return 0;
}
