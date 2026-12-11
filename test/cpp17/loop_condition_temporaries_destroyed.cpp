// A class temporary in a while/do/for condition, a for step or a switch
// condition is destroyed at the end of that full-expression, every round.
// pxx put the expression in the C loop header, where nothing destroyed
// it: one leak per iteration (and per switch). continue in a lowered do
// or for goes to the condition or the step.
#include <cstdio>

static int live, made;
struct G
{
  int v;
  explicit G (int x) : v (x) { live++; made++; }
  G (const G &o) : v (o.v) { live++; made++; }
  ~G () { live--; }
  bool lt (int x) const { return v < x; }
  int get () const { return v; }
};
static G mk (int x) { return G (x); }

static int w_continue (int n)
{
  int i = 0, s = 0;
  while (mk (i).lt (n))
    {
      i++;
      if (i % 2)
	continue;
      s += i;
    }
  return s;
}

static int do_continue (int n)
{
  int i = 0, s = 0;
  do
    {
      i++;
      if (i % 3 == 0)
	continue;
      s += i;
    }
  while (G (i).lt (n));
  return s;
}

static int for_step (int n)
{
  int s = 0;
  for (int i = 0; i < n; i += mk (1).get ())
    {
      if (i == 2)
	continue;
      s += i;
    }
  return s;
}

static int for_both_break (int n)
{
  int s = 0;
  for (int i = 0; G (i).lt (n); i += mk (2).get ())
    {
      if (i > 6)
	break;
      s += i;
    }
  return s;
}

static int for_return (int n)
{
  for (int i = 0; mk (i).lt (n); i++)
    if (i == 3)
      return i * 10;
  return -1;
}

static int nested (int n)
{
  int s = 0;
  for (int i = 0; mk (i).lt (n); i++)
    {
      int j = 0;
      while (G (j).lt (i))
	{
	  j++;
	  if (j == 2)
	    continue;
	  s += j;
	}
    }
  return s;
}

int main ()
{
  int r[6] = { w_continue (6), do_continue (8), for_step (5), for_both_break (20), for_return (9), nested (5) };
  std::printf ("%d %d %d %d %d %d live=%d made=%d\n", r[0], r[1], r[2], r[3], r[4], r[5], live, made);
  return 0;
}
