// f ({404u, "t", "body"}) with f (R1) and f (R2), both aggregates: R2's third
// member is a size_t, which a string literal does not convert to, so only
// R1 fits. A class without constructors was taken to fit any list (llvm
// Debuginfod's setResponse: HTTPResponse or StreamingHTTPResponse).
#include <cstdio>
#include <cstddef>
#include <functional>
struct SR { const char *p; SR(const char *s) : p(s) {} };
struct R1 { unsigned Code; const char *CT; SR Body; };
struct R2 { unsigned Code; const char *CT; size_t Len; std::function<int(int)> P; std::function<void(bool)> C = [](bool) {}; };
int f(R1 r) { return 1 + (int)r.Code; }
int f(R2 r) { return 2 + (int)r.Len; }
int main() { std::printf("%d %d\n", f({404u, "t", "body"}), f({1u, "t", 7u})); }
