#include <cstdio>
#include <type_traits>
class A { template <unsigned N> friend class F; A() = default; public: int n = 1; };

template <unsigned N> class F : public A {};
template <unsigned N> class G : public A {};
class H : public A { friend class Z; };
static_assert(std::is_default_constructible<F<2>>::value, "friend");
static_assert(!std::is_default_constructible<G<2>>::value, "not friend");
static_assert(!std::is_default_constructible<H>::value, "not friend 2");
int main() { F<3> f; std::printf("%d\n", f.n); }
