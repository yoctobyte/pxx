/* __attribute__((cleanup(fn))): fn(&v) runs when v leaves its scope --
   at the block's end, newest first; before a return (after its value is
   computed), break or continue that leaves the block; on every declarator
   that carries it; with the attribute before the type, before the name or
   after the declarator; inside a statement expression, after its value.
   It was read and dropped, so nothing ran.
   bug-c-the-cleanup-attribute-was-ignored. Equal to gcc. */
#include <stdio.h>
#include <stdlib.h>

static int live = 0;

static void say(int *p) { printf("  cleanup %d\n", *p); }
static void release(char **p) { if (*p) { live--; printf("  free %s\n", *p); free(*p); } }

static char *dup(const char *s)
{
    char *r = malloc(16);
    int i = 0;
    while (s[i] && i < 15) { r[i] = s[i]; i++; }
    r[i] = 0;
    live++;
    return r;
}

static int compute(int x)
{
    int a __attribute__((cleanup(say))) = x;
    if (x > 5) {
        int b __attribute__((cleanup(say))) = x * 10;
        return a + b;              /* value first, then b, then a */
    }
    a = a + 1;                     /* the cleanup sees the final value */
    return a;
}

static void loops(void)
{
    for (int i = 0; i < 4; i++) {
        int v __attribute__((cleanup(say))) = 100 + i;
        if (i == 1) continue;
        if (i == 3) break;
        printf("  body %d\n", i);
    }
    int n = 0;
    while (1) {
        __attribute__((cleanup(say))) int w = 200 + n;
        n++;
        if (n == 2) break;
    }
}

static int owner(void)
{
    char *s __attribute__((cleanup(release))) = dup("first");
    char *t __attribute__((cleanup(release))) = 0, *u __attribute__((cleanup(release))) = dup("third");
    printf("  owned %s %s\n", s, u);
    return live;
}

static int cells[3] = { 5, 6, 7 };

static void stmt_exprs(void)
{
    int a = ({ int t __attribute__((cleanup(say))) = 40; t + 2; });
    printf("  int %d\n", a);
    double d = ({ int t __attribute__((cleanup(say))) = 3; t * 1.5; });
    printf("  double %.2f\n", d);
    int v = *({ int t __attribute__((cleanup(say))) = 1; &cells[t + 1]; });
    printf("  deref %d\n", v);
    ({ int t __attribute__((cleanup(say))) = 9; if (t) printf("  void body\n"); });
    int n = ({ int o __attribute__((cleanup(say))) = 50;
               ({ int i __attribute__((cleanup(say))) = 51; i + o; }) + 1; });
    printf("  nested %d\n", n);
}

int main()
{
    printf("compute\n");
    printf("= %d\n", compute(2));
    printf("= %d\n", compute(7));
    printf("loops\n");
    loops();
    printf("owner\n");
    printf("live inside %d\n", owner());
    printf("live after %d\n", live);
    {
        int outer __attribute__((cleanup(say))) = 1;
        {
            int inner __attribute__((cleanup(say))) = 2;
            int inner2 __attribute__((cleanup(say))) = 3;
        }
        printf("between\n");
    }
    printf("stmt exprs\n");
    stmt_exprs();
    printf("end\n");
    return 0;
}
