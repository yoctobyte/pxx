#include <stdio.h>
#include <stddef.h>
#include <wchar.h>
typedef unsigned short c16; typedef unsigned c32;
wchar_t e1[] = L"\u00e9t\U0001f600"; c16 e2[] = u"\u00e9\U0001f600z"; c32 e3[] = U"\u20ac1";
wchar_t br[] = { L"braced" }; wchar_t un[][5] = { L"ab", L"cdef", { L"g" } }; wchar_t ex[3] = L"abc";
struct m { int a; wchar_t n[4]; c16 u[3]; const wchar_t *p; } ms[] = { { 1, L"xy", u"z", L"ptr" }, { 2, { L"q" }, u"abc", 0 } };
wchar_t dg[3][4] = { [2] = L"two", [0] = L"nul" };
static const struct { const char *n; const wchar_t *w; } mix[] = { { "narrow", L"wide" }, { "a\0b", L"a\0b" }, { "", L"" } };
const wchar_t *cat = L"one" " two" L" three"; const wchar_t *cat2 = "n" L"w";
static void w (const wchar_t *p, int n) { while (n--) printf ("%x.", (unsigned) *p++); putchar (' '); }
static void u (const c16 *p, int n) { while (n--) printf ("%x.", *p++); putchar (' '); }
static const wchar_t *pick (int i) { static const wchar_t *const t[] = { L"zero", L"one", L"two" }; return i < 3 ? t[i] : L"many"; }
const c16 *r16 (void) { return u"ret"; }
#define T(x) _Generic ((x), const wchar_t *: 1, wchar_t *: 2, char *: 3, unsigned short *: 4, default: 9)
int main (void)
{
  wchar_t l2[2][4] = { L"ab", { L"xyz" } }; c16 l3[][3] = { u"a", u"bcd" }; wchar_t l4[] = { L"loc" }; struct m lm = { 7, L"in", u"st", L"lp" };
  int i; const wchar_t *p = L"walk"; const wchar_t *q;
  w (e1, 4); u (e2, 5); w ((wchar_t *) e3, 3); printf ("%d %d %d\n", (int) sizeof e1, (int) sizeof e2, (int) sizeof e3);
  w (br, 7); w (un[0], 15); w (ex, 3); printf ("%d %d\n", (int) sizeof br, (int) sizeof un);
  for (i = 0; i < 2; i++) { w (ms[i].n, 4); u (ms[i].u, 3); printf ("%d ", (int) (ms[i].p ? wcslen (ms[i].p) : 99)); } w (dg[0], 12); putchar ('\n');
  for (i = 0; i < 3; i++) { printf ("%s/%d ", mix[i].n, (int) wcslen (mix[i].w)); w (mix[i].w, 1); } w (mix[1].w, 4); putchar ('\n');
  w (l2[0], 8); u (l3[0], 6); w (l4, 4); w (lm.n, 4); u (lm.u, 3); w (lm.p, 3); printf ("%d %d\n", (int) sizeof l3, (int) sizeof l4);
  w (cat, 14); w (cat2, 3); printf ("%x %x %x %d %d\n", L"index"[2], *L"deref", u"hw"[1], T (L"g"), T (u"g"));
  for (i = 0; i < 5; i++) printf ("%d ", (int) wcslen (pick (i))); u (r16 (), 4); q = p + 2; printf ("%d %d %x\n", (int) (wcschr (p, L'k') - p), wcscmp (L"abc", L"abd") < 0, *q);
  printf ("%ls|%d|%d\n", L"printed", (int) wcslen (L"0123456789012345678901234567890"), (int) ((size_t) L"x" % 4 + (size_t) L"abcde" % 4 + (size_t) u"q" % 2));
  return 0;
}
