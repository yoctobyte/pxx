#include <stdio.h>
#include <stddef.h>
typedef unsigned short c16; typedef unsigned c32;
struct r { const wchar_t *p; int k; const c16 *u; };
static const wchar_t *const t1[] = { L"q", L"", L"\x1f600\x41", L"ab" L"cd" };
const wchar_t *t2[2][2] = { { L"a1", L"b22" }, { L"c", 0 } };
const wchar_t *g1 = L"glob"; const c16 *g2 = u"xyz"; const c32 *g3 = U"\x1f600z";
static struct r r1 = { L"one", 1, u"uu" };
struct r r2[] = { { L"two", 2, u"v" }, { .k = 3, .p = L"three" } };
const wchar_t *g4 = L"offset" + 3; const wchar_t *t3[4] = { [2] = L"des" };
const wchar_t *g5 = (const wchar_t *) L"cast"; const void *g6 = L"void"; 
wchar_t a1[] = L"arr"; wchar_t a2[2][4] = { L"ab", L"xyz" }; struct { wchar_t n[5]; int z; } s1 = { L"mem", 9 };
static void w (const wchar_t *p) { if (!p) { printf ("null "); return; } if ((long) p & 3) printf ("MISALIGNED "); for (; *p; p++) printf ("%x.", (unsigned) *p); printf (" "); }
static void u (const c16 *p) { if (!p) { printf ("null "); return; } for (; *p; p++) printf ("%x.", *p); printf (" "); }
int main (void)
{
  static const wchar_t *const l1[] = { L"loc", L"x" }; static const c16 *l2 = u"st"; static struct r l3 = { L"sr", 1, u"q" };
  int i;
  for (i = 0; i < 4; i++) w (t1[i]); printf ("\nt2 "); for (i = 0; i < 4; i++) w (t2[i / 2][i % 2]); printf ("\ng ");
  w (g1); u (g2); w ((const wchar_t *) g3); printf ("\nr "); w (r1.p); u (r1.u); for (i = 0; i < 2; i++) { w (r2[i].p); u (r2[i].u); printf ("%d ", r2[i].k); }
  printf ("\ng4 "); w (g4); for (i = 0; i < 4; i++) w (t3[i]); w (g5); w (g6); printf ("\na "); w (a1); w (a2[0]); w (a2[1]); w (s1.n); printf ("%d %d\nl ", s1.z, (int) sizeof a1);
  w (l1[0]); w (l1[1]); u (l2); w (l3.p); u (l3.u); printf ("%d %d\n", (int) (sizeof t1 / sizeof t1[0]), (int) sizeof L"abc");
  return 0;
}
