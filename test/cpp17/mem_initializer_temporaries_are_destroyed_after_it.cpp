// A mem-initializer is a full-expression: the temporaries it makes (here
// the by-value C parameter of the base's or member's constructor) are
// destroyed after it, with an empty constructor body too. The shape of
// llvm unique_function's `UniqueFunctionBase (CallableT Callable, ...)`
// reached from `unique_function (CallableT Callable) : Base (std::forward
// <CallableT> (Callable), ...)`.
#include <cstdio>
#include <utility>
struct C { static int k, d; C() { ++k; } C(const C &) { ++k; } C(C &&) { ++k; } ~C() { ++d; } };
int C::k = 0, C::d = 0;
struct B1 { B1(C, int) {} };
struct D1 : B1 { D1(C t) : B1(std::move(t), 0) {} };
struct B2 { template <class T> B2(T, int) {} };
struct D2 : B2 { template <class T> D2(T t) : B2(std::forward<T>(t), 0) {} };
struct M1 { B1 b; M1(C t) : b(std::move(t), 0) {} };
struct M2 { B1 b{C{}, 1}; M2() {} };
struct V : virtual B1 { V(C t) : B1(std::move(t), 2) {} };
#define P(s) do { int k0 = C::k, d0 = C::d; s; std::printf("%d/%d ", C::k - k0, C::d - d0); } while (0)
int main() {
  P({ D1 x(C{}); }); P({ D2 x(C{}); }); P({ M1 x(C{}); }); P({ M2 x; }); P({ V x(C{}); });
  P({ auto l = [c = C{}] {}; D2 z{std::move(l)}; });
  std::printf("\n");
}
