// A braced list element is checked against the parameter it goes to:
// for a class with constructors one of them must take it, a scalar takes
// at most one plain element, and an aggregate's member of a class with
// constructors likewise. llvm PassBuilder's `Pipeline = {{"function",
// {{"loop", std::move (*Pipeline)}}}}` chose operator= (optional &&)
// through optional (U &&) and vector (InputIt, InputIt), neither of which
// takes it, and had no optional to build.
#include <cstdio>
#include <optional>
#include <vector>
struct PE { const char *Name; std::vector<PE> Inner; };
struct A { std::vector<PE> v; };
int mm(A &&) { return 1; }
int mm(std::vector<PE> &&) { return 2; }
int main() {
  bool m = true;
  std::optional<std::vector<PE>> P = std::vector<PE>{PE{"a", {}}, PE{"b", {}}};
  P = {{"function", std::move(*P)}};
  P = {{"function", {{m ? "loop-mssa" : "loop", std::move(*P)}}}};
  std::vector<PE> w;
  std::printf("%d %zu %s %s %zu\n", mm({{"x", w}}), P->size(), (*P)[0].Name, (*P)[0].Inner[0].Name, (*P)[0].Inner[0].Inner[0].Inner.size());
}
