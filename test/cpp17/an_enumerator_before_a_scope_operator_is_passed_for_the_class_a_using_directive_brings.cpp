// [basic.lookup.qual]/1: the name before :: is looked up for namespaces,
// types and templates only. The enumerator Target (an unnamed namespace's
// unscoped enum) is passed by; the class Target that a using-directive
// brings into the global scope is found. llvm TextStubV5.cpp's
// `Target::create (TargetStr.value ())` looped here for over 30 minutes.
#include <cstdio>
namespace ns { namespace mach {
class Target { public: int v; static Target create(int x) { Target t; t.v = x; return t; } };
} }
using namespace ns;
using namespace ns::mach;
namespace {
enum Key : unsigned long { Version = 0, Target, Targets };
}
namespace P {
int f(int s) { auto t = Target::create(s); return t.v + (int)Targets; }
}
int main() { std::printf("%d %d\n", P::f(5), (int)Key::Target); }
