// A GNU variable-length array (`char w[n]` in a function) was emitted as
// `char w[]`: no storage, sizeof (w) was 1, and writes went past the
// frame. The bound stays an expression; C keeps the runtime sizeof.
#include <cstdio>
#include <cstring>
struct P { int a, b; };
static unsigned long fill(int n)
{
  char w[n];
  std::memset(w, 'x', sizeof(w));
  int x[n + 2];
  for (int i = 0; i < n + 2; i++) x[i] = i;
  P ps[n];
  for (int i = 0; i < n; i++) ps[i] = P{i, -i};
  return sizeof(w) * 1000000 + sizeof(x) * 1000 + sizeof(ps) +
         (unsigned long)(w[n - 1] + x[n + 1] + ps[n - 1].a) * 0;
}
template <class T> static unsigned long tsize(int n) { T buf[n]; buf[0] = T(); return sizeof(buf); }
int main()
{
  unsigned long total = 0;
  for (int n = 1; n <= 9; n += 4) total += fill(n);
  std::printf("%lu %lu %lu %lu\n", fill(5), total, tsize<double>(3), tsize<short>(11));
  return 0;
}
