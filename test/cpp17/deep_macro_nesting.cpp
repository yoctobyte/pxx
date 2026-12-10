// Function-like macros nested past 32 expansion levels keep every argument
// (gcc insn-extract.cc: seven XEXP around an XVECEXP expanded the outer
// argument to nothing, `u.fld[]`). The per-level scratch strings were 33
// globals with no branch past level 32, and the per-level argument slots
// past level 17 were written out of bounds.
#include <stdio.h>
struct node; union fld { node *rt_rtx; struct vecn *rt_rtvec; };
struct vecn { node *elem[2]; };
struct node { int id; struct { union fld fld[2]; } u; };
#define RTL_CHECK2(RTX, N, C1, C2)  ((RTX)->u.fld[N])
#define RTVEC_ELT(RTVEC, I)	    ((RTVEC)->elem[I])
#define XEXP(RTX, N)	(RTL_CHECK2 (RTX, N, 'e', 'u').rt_rtx)
#define XVEC(RTX, N)	(RTL_CHECK2 (RTX, N, 'E', 'V').rt_rtvec)
#define XVECEXP(RTX, N, M)	RTVEC_ELT (XVEC (RTX, N), M)
static node n[16];
int main () {
  for (int i = 0; i < 15; i++) { n[i].id = i; n[i].u.fld[0].rt_rtx = &n[i + 1]; n[i].u.fld[1].rt_rtx = &n[i + 1]; }
  n[15].id = 15; static vecn v = { { &n[0], &n[0] } }; static node top; top.id = 99; top.u.fld[0].rt_rtvec = &v;
  node *a = XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (XVECEXP (&top, 0, 0), 1), 0), 0), 0), 0), 1), 0);
  node *b = XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (&n[0], 1), 0), 0), 0), 0), 1), 0), 1), 0), 0), 1), 0);
  printf ("%d %d\n", a->id, b->id); return 0; }
