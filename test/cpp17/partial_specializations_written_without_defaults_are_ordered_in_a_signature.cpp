// Ty<T0> and Ty<T0, T1> of a primary whose parameters default to void:
// Ty<int> (Ty<int, void, void>) matches both, Ty<T0> is more specialized.
// Ordered as written, one argument against two, neither was, and a
// return type typename Ty<T0>::T failed deduction (llvm PatternMatch's
// m_Intrinsic<ID> (a, b) through m_Intrinsic_Ty).
#include <cstdio>
template <typename T0 = void, typename T1 = void, typename T2 = void> struct Ty;
template <typename T0> struct Ty<T0> { using T = int; };
template <typename T0, typename T1> struct Ty<T0, T1> { using T = long; };
template <typename T0> typename Ty<T0>::T f(const T0 &) { return 1; }
template <typename T0, typename T1> typename Ty<T0, T1>::T g(const T0 &, const T1 &) { return 2; }
template <typename T0, typename T1, typename T2> struct Ty<T0, T1, T2 *> { using T = short; };
template <typename T0> typename Ty<T0, T0, T0 *>::T k(const T0 &) { return 3; }
int main() { std::printf("%d %ld %d %d %d\n", (int)f(1), (long)g(1, 'c'), (int)sizeof(f(1)), (int)sizeof(g(1, 2)), (int)sizeof(k(1)) + k(1)); }
