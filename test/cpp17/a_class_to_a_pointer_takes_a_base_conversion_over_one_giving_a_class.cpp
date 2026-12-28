#include <cstdio>
struct RT { int v; };
template <typename T> struct CQ { const T *p; operator bool() const { return p; } };
template <typename T> struct PB { CQ<T> s; operator const T *() const { return s.p; } };
template <typename T> struct PA : PB<T> {};
template <typename T> struct P : PA<T> { operator CQ<T>() const { return this->s; } };
static RT r{21};
P<RT> get(bool b) { P<RT> x; x.s.p = b ? &r : nullptr; return x; }
int main() {
  int n = 0;
  if (const RT *q = get(true)) n += q->v;
  if (const RT *q = get(false)) n += 100;
  const RT *z = get(true);
  CQ<RT> c = get(true);
  std::printf("%d %d %d\n", n, z->v, c.p->v);
}
