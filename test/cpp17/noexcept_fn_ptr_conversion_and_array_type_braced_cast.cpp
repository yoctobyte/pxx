// Two shapes fmt met:
// 1. a noexcept function (or pointer to one) passed where a plain function
//    pointer is expected ([conv.fctptr]; fmt's do_report_error
//    (format_system_error, ...)).
// 2. A {..} with A an array type: a prvalue array, bound from the list
//    (fmt's FMT_APPLY_VARIADIC: `(void) unused {0, (expr, 0)...}`).
#include <cstdio>
namespace d { struct buf { int n = 0; }; }
void fse (d::buf &b, int c, const char *) noexcept { b.n = c; }
using ff = void (*) (d::buf &, int, const char *);
int rep (ff f, int c) noexcept { d::buf b; f (b, c, ""); return b.n; }
int over (void (*) (int)) { return 1; }
int over (long) { return 2; }
void ne (int) noexcept {}
template <typename T> void bump (int &k) { k += sizeof (T); }
template <typename... T> int run () {
  int k = 0;
  using unused = int[];
  (void) unused { 0, (bump<T> (k), 0)... };
  return k;
}
int main () {
  void (*p) (int) noexcept = ne; void (*q) (int) = p;
  using A = int[];
  int s = 0;
  for (int v : A { 1, 2, 3 }) s += v;
  using B = int[4];
  int t = 0;
  for (int v : B { 5, 6 }) t += v;
  printf ("%d %d %d %d\n", rep (fse, 4), rep (&fse, 5), over (ne), over (p) + (q != nullptr));
  printf ("%d %d %d %d %d\n", run<> (), run<char> (), run<char, int, double> (), s, t);
}
