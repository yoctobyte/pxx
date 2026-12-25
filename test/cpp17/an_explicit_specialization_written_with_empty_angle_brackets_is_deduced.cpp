// `template <> R f<> (args)` deduces all of f's arguments from its
// signature, as `template <> R f (args)` does, and is chained to the f
// whose type it has, not to another overload of the name (llvm
// EdgeBundles.cpp's WriteGraph<> for EdgeBundles; the primary's body,
// instantiated instead, needed GraphTraits<EdgeBundles>).
#include <cstdio>
template <class G> struct GT;
template <class G> int nodes(const G &g) { return GT<G>::count(g); }
template <class G> int WG(int o, const G &g) { return o + nodes(g); }
template <class G> int WG(const G &g) { return WG(1, g); }
struct EB { int n = 4; };
template <> int WG<>(int o, const EB &g) { return o * 100 + g.n; }
template <class T> int sz(const T &) { return sizeof(T); }
template <> int sz<>(const char &) { return 100; }
int main() { EB e; std::printf("%d %d %d\n", WG(e), sz(1), sz('c')); }
