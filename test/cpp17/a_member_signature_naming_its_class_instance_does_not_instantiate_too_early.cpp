// A member function of a class template returning a template-id over its
// own class (SmallVector<Interval, 2> in llvm's Interval<T>): the instance
// was made while Interval<I> was being cloned, sizeof (T) not known yet,
// so its sizeof-based member type never folded and push_back had no
// parameter type (llvm SandboxVectorizer Interval.cpp).
#include <cstdio>
#include <type_traits>
#include <utility>
template <class T> struct VB {
  static constexpr bool ByVal = sizeof(T) <= 2 * sizeof(void *);
  using VP = std::conditional_t<ByVal, T, const T &>;
  T buf[4]; unsigned n = 0;
  void push_back(VP e) { buf[n++] = e; }
  template <class... A> T &emb(A &&...a) { push_back(T(std::forward<A>(a)...)); return buf[n - 1]; }
};
template <class T, unsigned N> struct SV : VB<T> {};
struct Ins { Ins *next = nullptr; };
template <typename T> class Iv {
public:
  T *Top, *Bottom;
  Iv() : Top(nullptr), Bottom(nullptr) {}
  Iv(T *a, T *b) : Top(a), Bottom(b) {}
  SV<Iv, 2> minus(const Iv &O) { SV<Iv, 2> R; R.emb(Top, O.Bottom); R.emb(O.Top, Bottom); return R; }
};
int main() {
  Ins a, b; Iv<Ins> x(&a, &b);
  auto r = x.minus(x);
  std::printf("%d %d %d %d\n", (int)r.n, (int)(r.buf[0].Bottom == &b), (int)VB<Iv<Ins>>::ByVal,
              (int)std::is_same<VB<Iv<Ins>>::VP, Iv<Ins>>::value);
}
