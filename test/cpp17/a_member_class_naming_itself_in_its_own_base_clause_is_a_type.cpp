// struct V : adaptor<V, int *, V *> inside a class: whether `:` starts the
// bases or a bit-field was decided by parsing the whole template-id first,
// whose arguments name V before it is entered, and `V *` read as a
// multiplication ("expected an expression", llvm SelectionDAGNodes.h:1049,
// SDNode::value_op_iterator). A bit-field of a constant still is one.
#include <cstdio>
template <typename D, typename It, typename P = It *> struct adaptor { int k = 3; };
template <int N> struct W { static constexpr int v = N; };
namespace ns { template <class T> struct base { int b = 7; }; }
struct N3 {
  struct V : adaptor<V, int *, V *> {};
  struct U : ns::base<U *> {};
  enum E { A = 2 };
  struct F { int f : W<3>::v; int g : A; } fb;
};
int main() { N3::V v; N3::U u; N3 n; n.fb.f = 5; n.fb.g = 1; std::printf("%d %d %d %d %zu\n", v.k, u.b, n.fb.f, n.fb.g, sizeof(N3::F)); }
