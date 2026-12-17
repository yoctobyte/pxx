// A template argument naming an enumerator found through a base class of
// the enclosing class: llvm PointerSumTypeTest's TEST_F bodies (classes
// derived from the fixture) call a.is<Int1> (). The argument folded to 0
// and every is<N> was is<Float>.
#include <cstdio>
template <typename TagT> struct PS {
  TagT t;
  TagT getTag() const { return t; }
  template <TagT N> bool is() const { return N == getTag(); }
};
namespace {
struct Fix {
  enum Kinds { Float, Int1, Int2 };
  typedef PS<Kinds> SumType;
  SumType a{Float}, b{Int1};
};
struct Body : Fix {
  void run() { std::printf("%d %d %d %d %d %d\n", a.is<Float>(), a.is<Int1>(), a.is<Int2>(), b.is<Float>(), b.is<Int1>(), b.is<Int2>()); }
};
}
int main() { Body x; x.run(); }
