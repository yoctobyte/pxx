// A qualified name &C::m found in two different bases of C is ambiguous
// ([class.member.lookup]); in a template argument that is a substitution
// failure. pxx took the first base's member, so llvm YAMLTraits'
// has_FlowTraits never saw a type's own flow and flow sequences were
// written in block style (YAMLIO.TestReadWriteMyFlowSequence).
#include <cstdio>
#include <type_traits>
template <class T, T> struct SameType;
template <typename T, bool Enabled = std::is_class_v<T>> struct has_FlowTraits { static const bool value = false; };
template <class T> struct has_FlowTraits<T, true> {
  struct Fallback { bool flow; };
  struct Derived : T, Fallback {};
  template <typename C> static char (&f(SameType<bool Fallback::*, &C::flow> *))[1];
  template <typename C> static char (&f(...))[2];
  static bool const value = sizeof(f<Derived>(nullptr)) == 2;
};
struct WithFlow { static const bool flow = true; };
struct WithFlowField { bool flow; };
struct Without { int x; };
int main() {
  std::printf("%d %d %d %d\n", has_FlowTraits<WithFlow>::value, has_FlowTraits<WithFlowField>::value,
              has_FlowTraits<Without>::value, has_FlowTraits<int>::value);
}
