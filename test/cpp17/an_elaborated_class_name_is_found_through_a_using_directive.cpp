// `class Error E = ...` where a base's member function Error hides the
// class a::Error, reached through `using namespace a`: the elaborated
// name is a::Error. A new class Error was declared instead (llvm
// DarwinAsmParser.cpp under `using namespace llvm`: toString (std::move
// (E)) had no constructor of llvm::Error).
#include <cstdio>
namespace a { class Error { int v; public: Error(int x) : v(x) {} Error(Error &&o) : v(o.v) {} explicit operator bool() const { return v != 0; } int get() const { return v; } };
int take(Error e) { return e.get(); } }
using namespace a;
static Error parse(int x) { return Error(x); }
namespace {
struct B { bool Error(int loc, int code) { std::printf("err %d %d\n", loc, code); return true; } };
struct P : B { bool run(int x) { if (class Error E = parse(x)) return Error(1, take(static_cast<class Error &&>(E))); return false; } };
}
int main() { P p; int r0 = p.run(0); int r7 = p.run(7); std::printf("%d %d\n", r0, r7); }
