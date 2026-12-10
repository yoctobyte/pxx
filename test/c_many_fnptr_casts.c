/* SPDX-License-Identifier: Zlib */
/* Equal function-pointer casts share one signature: each cast used to
   register a new procedure, and a table of 20000 of them (gcc's generated
   insn-output.cc) ran past MAX_PROCS. Different signatures stay apart, and
   a pointer to a function returning a function pointer still calls through
   both levels. Exit code 42 when all is well. */
static int f(int a) { return a; }
static long g(long a, long b) { return a + b; }
static int (*pick(int k))(int) { return k ? f : 0; }
struct op { int (*p)(int); long (*q)(long, long); };
#define E {.p = ((int (*)(int))(f)), .q = ((long (*)(long, long))(g))},
#define E10 E E E E E E E E E E
#define E100 E10 E10 E10 E10 E10 E10 E10 E10 E10 E10
#define E1000 E100 E100 E100 E100 E100 E100 E100 E100 E100 E100
static struct op t[] = {
  E1000 E1000 E1000 E1000 E1000 E1000 E1000 E1000 E1000 E1000
  E1000 E1000 E1000 E1000 E1000 E1000 E1000 E1000 E1000 E1000
};
int main(void)
{
  int (*(*pp)(int))(int) = pick;
  int r = 0;
  if (sizeof t / sizeof t[0] == 20000) r += 10;
  if (t[19999].p(12) == 12) r += 10;
  if (t[5].q(10, 2) == 12) r += 10;
  if (pp(1)(12) == 12 && pp(0) == 0) r += 12;
  return r;
}
