// After `using Base::Base;` (inheriting constructors) the alias Base is
// still a type before `::`: `using Base::operator=;` names the base's
// operator=. pxx's lookup of Base found the using-declaration, which is
// no scope, and stopped at "`Base` is not a namespace or class" (llvm
// PointerUnion.h's PointerUnionMembers, TypeSwitch's `using BaseT::Case`;
// reported by frank, from LLVM unit tests).
#include <cstdio>
namespace pu {
template <typename D, int I, typename... Ts> struct M { int v = 0; M () = default; M (int x) : v (x) {} void operator= (long) {} };
template <typename D, int I, typename T, typename... Ts>
struct M<D, I, T, Ts...> : M<D, I + 1, Ts...> {
  using Base = M<D, I + 1, Ts...>;
  using Base::Base;
  M () = default;
  M (T x) : Base (I * 10 + (int) x) {}
  using Base::operator=;
  D &operator= (T) { return static_cast<D &> (*this); }
};
struct U : M<U, 0, char, short> { using M::M; };
int run () { U u ((short) 3); U w ((char) 4); std::printf ("%d %d\n", u.v, w.v); return 0; }
}
int main () { return pu::run (); }
