/* -mindirect-branch=thunk-extern: every call through a pointer and every
   computed goto goes through a thunk (c_retpoline_thunks.S), which counts
   itself. 8 of them are in this file: 3 calls and 5 gotos; the runtime's own
   may add some. Without the flag there are none. */
typedef double (*DF)(double, int); typedef struct { long a, b, c; } Big;
struct Ops { int (*op)(int); Big (*big)(int); int (*va)(const char *, ...); };
int printf(const char *, ...);
unsigned long thunk_calls;
static int twice(int x) { return x * 2; }
static double mix(double d, int i) { return d * i; }
static Big big(int i) { Big b = { i, i + 1, i + 2 }; return b; }
static int nine(int a, int b, int c, int d, int e, int f, int g, int h, int i) { return a + b * 2 + c * 3 + d + e + f + g * 7 + h * 8 + i * 9; }
static struct Ops ops = { twice, big, printf };
static int run(const unsigned char *p)
{
    static void *tab[] = { &&inc, &&dbl, &&out };
    int v = 1;
    goto *tab[*p++];
inc: v++; goto *tab[*p++];
dbl: v *= 2; goto *tab[*p++];
out: return v;
}
int main(void)
{
    static const unsigned char prog[] = { 0, 1, 1, 0, 2 };
    DF df = mix; int (*n9)(int, int, int, int, int, int, int, int, int) = nine;
    Big b = ops.big(5);
    int v = ops.op(21);
    double d = df(1.5, 3);
    int w = n9(1, 2, 3, 4, 5, 6, 7, 8, 9);
    int r = run(prog);
    unsigned long n = thunk_calls;
    ops.va("%d %g %ld %d %d\n", v, d, b.c, w, r);
    printf("through a thunk: %s\n", n >= 8 ? "all" : n ? "some" : "none");
    return 0;
}
