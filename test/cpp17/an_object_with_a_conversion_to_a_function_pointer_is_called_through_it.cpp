// An object with no operator() but a conversion to a function pointer is
// called through it ([over.call.object]/2): llvm's cl::opt<FunctionPassCtor>
// ISHeuristic, `return ISHeuristic (this, OptLevel);` (SelectionDAGISel.cpp),
// "the called object has no operator()".
#include <cstdio>
typedef int (*Ctor)(int, int);
static int add(int a, int b) { return a + b; }
static int mul(int a, int b) { return a * b; }
template <class T> struct storage { T v; operator T() const { return v; } };
template <class T> struct opt : storage<T> { explicit opt(T t) { this->v = t; } };
struct ref_conv { using F = int(int, int); operator F &() const { return mul; } };
int main() {
  opt<Ctor> o(&add);
  ref_conv r;
  std::printf("%d %d\n", o(2, 3), r(4, 5));
}
