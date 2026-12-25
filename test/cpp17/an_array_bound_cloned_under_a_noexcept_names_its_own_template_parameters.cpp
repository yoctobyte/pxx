// SV<std::pair<int, int>, 8>'s bound `N * sizeof (T)`, cloned while
// std::pair's noexcept was evaluated (no scope on the bound's nodes,
// CxiCurScope elsewhere), kept the name N: "N was not declared"
// (llvm SmallVectorStorage, Evaluator.cpp, Attributor.h).
#include <cstdio>
#include <utility>
template <class T, unsigned N> struct SV { alignas(T) char Inl[N * sizeof(T)]; };
template <class M> struct PVS { SV<M, 8> Set; };
using PS = PVS<std::pair<int, int>>;
template <class S, class B> struct W : B, S {};
struct A { int a; };
struct X : W<PS, A> { using Base = W<PS, A>; };
int main() { std::printf("%d %d\n", (int)sizeof(PS), (int)sizeof(X)); }
