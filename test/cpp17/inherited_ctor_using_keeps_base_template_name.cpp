// `using CS::CS;` (inheriting constructors) inside a class derived from a
// specialization of CS: CS<...> there still names the base's template
// (cmake's cmListFileBacktrace and its `friend class cmConstStack<...>;`)
#include <cstdio>
template <typename T, typename Stack>
class CS {
public:
  CS() : n(3) {}
  explicit CS(int v) : n(v) {}
  int n;
};
struct Ctx { int x; };
class BT : public CS<Ctx, BT> {
  using CS::CS;
  friend class CS<Ctx, BT>;
public:
  BT() = default;
  explicit BT(long v) : CS<Ctx, BT>(int(v) * 2) {}
  int twice() const { return CS<Ctx, BT>::n * 2; }
};
int main() {
  BT a;
  BT b(7L);
  std::printf("%d %d %d\n", a.n, b.n, b.twice());
  return 0;
}
