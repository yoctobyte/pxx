// decltype(auto) f (R &t) { return t; }: the declared type of t, R &. It
// was R, a copy, so bump (f (r)) had no viable function and llvm
// Casting.h's unwrapValue gave dyn_cast_or_null<MDNode> (TrackingMDRef &)
// a temporary (MetadataLoader.cpp).
#include <cstdio>
struct R { int v; };
void bump(R &r) { r.v += 5; }
decltype(auto) f1(R &t) { return t; }
template <typename T> decltype(auto) f2(T &t) { return t; }
template <typename T> decltype(auto) f3(T &t) { return f1(t); }
struct S { static decltype(auto) g(R &t) { return t; } };
template <typename T> struct VS { static inline decltype(auto) g(T &t) { return t; } };
int main() { R r{1}; bump(f1(r)); bump(f2(r)); bump(f3(r)); bump(S::g(r)); bump(VS<R>::g(r)); std::printf("%d\n", r.v); }
