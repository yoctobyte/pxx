/* SPDX-License-Identifier: Zlib */
/* 4000 consecutive case labels on one statement. Each label used to parse
   the next as its statement, nesting a block per label, and the recursive
   lowering ran out of stack at about 1600 (gcc's generated
   insn-latencytab.cc has a run of 1642). Labels before `}`, a named label,
   a case range and fallthrough check that the flat form keeps meaning.
   Exits 42 on success. */
#define C1(x) case (x):
#define C10(x) C1(x) C1(x + 1) C1(x + 2) C1(x + 3) C1(x + 4) C1(x + 5) C1(x + 6) C1(x + 7) C1(x + 8) C1(x + 9)
#define C100(x) C10(x) C10(x + 10) C10(x + 20) C10(x + 30) C10(x + 40) C10(x + 50) C10(x + 60) C10(x + 70) C10(x + 80) C10(x + 90)
#define C1000(x) C100(x) C100(x + 100) C100(x + 200) C100(x + 300) C100(x + 400) C100(x + 500) C100(x + 600) C100(x + 700) C100(x + 800) C100(x + 900)

static int big (int x)
{
  switch (x)
    {
    C1000 (0) C1000 (1000) C1000 (2000) C1000 (3000)
      return 1;
    case 5000 ... 5009:
    case 6000:
    default:
      return 2;
    }
}

static int fall (int x)
{
  int r = 0;
  switch (x)
    {
    case 1:
    case 2:
      r += 10;
    case 3:
    again:
    case 4:
      r += 1;
      if (r == 1) goto again;
      break;
    case 5:
    case 6:
    }
  return r;
}

int main (void)
{
  if (big (0) != 1 || big (3999) != 1 || big (2500) != 1) return 1;
  if (big (4000) != 2 || big (5005) != 2 || big (-1) != 2) return 2;
  if (fall (1) != 11 || fall (3) != 2 || fall (4) != 2 || fall (5) != 0) return 3;
  return 42;
}
