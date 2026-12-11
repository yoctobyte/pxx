// equal to g++ (frank's repro): an object declared in a for-init is
// destroyed when a goto leaves the loop. gcc's FOR_EACH_IMM_USE_STMT
// declares auto_end_imm_use_stmt_traverse there; a skipped destructor left a
// stack iter_node linked into an SSA name's use list (-O2 SIGSEGVs).
#include <cstdio>

static int live;
static char trail[256];
static int tl;
struct guard
{
  int id;
  guard (int i) : id (i) { live++; trail[tl++] = 'a' + id; }
  ~guard () { live--; trail[tl++] = 'A' + id; }
};

static int f_break (int n)
{
  int s = 0;
  for (guard g (0); s < 10; s++)
    if (s == n)
      break;
  return s;
}

static int f_return (int n)
{
  for (guard g (1); ; n++)
    if (n > 3)
      return n;
}

static int f_continue_outer (int n)
{
  int s = 0;
  for (int i = 0; i < n; i++)
    {
      for (guard g (2); s < 100; s++)
	if (s % 3 == 0)
	  {
	    s++;
	    goto next;
	  }
    next:;
    }
  return s;
}

static int f_inner_continue_outer (int n)
{
  int s = 0;
  for (int i = 0; i < n; i++)
    for (guard g (3); ; )
      {
	s++;
	break;
      }
  return s;
}

static int f_switch (int n)
{
  int s = 0;
  switch (n)
    {
    case 1:
      for (guard g (4); ; )
	{
	  s = 7;
	  break;
	}
      break;
    default:
      break;
    }
  return s;
}

static int f_nested_return (int n)
{
  for (guard g (5); n < 10; n++)
    for (guard h (6); n < 10; n++)
      if (n == 4)
	return n;
  return -1;
}

int main ()
{
  int r = f_break (3) + f_return (0) + f_continue_outer (3) + f_inner_continue_outer (2)
	  + f_switch (1) + f_nested_return (2);
  trail[tl] = 0;
  std::printf ("%d live=%d %s\n", r, live, trail);
  return 0;
}
