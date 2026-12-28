// A using-directive looks up only namespace names ([namespace.udir]/1).
// glibc's function index () at the global scope hid clang::index under
// `using namespace clang; using namespace index;`, and nothing in index
// was found (clang lib/Index: "IndexingContext is not a namespace or class").
#include <cstdio>
#include <strings.h>

namespace clang {
namespace index {
struct IndexingContext { int a, b; };
int depth() { return 7; }
}
}

using namespace clang;
using namespace index;

int main() {
  IndexingContext c{1, 2};
  std::printf("%d %d %d\n", (int)sizeof(IndexingContext), c.b, depth());
  std::printf("%d\n", ::index("abc", 'b') != nullptr);
}
