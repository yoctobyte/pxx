// Converting one argument through a constructor whose default argument
// calls an OVERLOADED function ran a second overload resolution in the
// middle of converting the outer call's arguments. That refilled the
// shared conversion arrays, so the later arguments were converted by the
// inner call's row; a zero-argument inner call freed them, and pxx crashed
// on 39 of gcc's files.
#include <cstdio>

static int pick (int v) { return v * 2; }
static int pick (double v) { return (int) (v * 3); }
static int pick (const char *) { return -1; }
static int pick () { return 9; }

struct S
{
  int a, b;
  S (int a_, int b_ = pick ()) : a (a_), b (b_) { }
};

struct D
{
  double d;
  D (double v) : d (v) { }
};

static int use (S s, double x, long y, D z, const char *w)
{
  return s.a * 1000 + s.b * 100 + (int) (x * 10) + (int) y + (int) z.d + (w ? 7 : 0);
}

int main ()
{
  std::printf ("%d %d\n", use (3, 1, 2, 4, "w"), use (S (1, pick (2.0)), 2.5f, 'a', 1.5, nullptr));
  return 0;
}
