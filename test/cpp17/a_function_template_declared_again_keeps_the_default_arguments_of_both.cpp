#include <cstdio>
struct CB { int k = 7; };
template <typename FT> int make(FT *f, CB *cb = nullptr);
template <typename FT> int make(FT &f, int n);
template <typename FT> int make(FT &f, int n) { return f * n; }
template <typename FT> int make(FT *f, CB *cb) { return *f + (cb ? cb->k : 100); }
template <typename T> int pick(T, int = 1);
template <typename T> int pick(T t, int n) { return (int)t + n; }
int main() { int m = 5; CB c; std::printf("%d %d %d %d\n", make(&m), make(&m, &c), make(m, 3), pick(2.0)); }
