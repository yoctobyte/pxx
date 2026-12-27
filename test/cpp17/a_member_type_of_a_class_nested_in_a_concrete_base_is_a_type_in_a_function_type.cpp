#include <cstdio>
// a member type of a class nested in a concrete base specialization,
// found unqualified, in a function type (llvm PassBuilderCallbacksTest's
// MOCK_METHOD2 (run, Analysis::Result (Function &, FunctionAnalysisManager &)))
template <class F> struct Sig;
template <class R, class A, class B> struct Sig<R(A, B)> { static const int n = 2; typedef R Ret; };
template <class D, class U> struct Base {
  struct Analysis { struct Result { int v = 9; }; };
};
template <class U> struct Handle;
template <> struct Handle<int> : Base<Handle<int>, int> {
  typedef Sig<Analysis::Result(int &, long &)> S;
  S::Ret make() { return S::Ret(); }
};
int main() { Handle<int> h; std::printf("%d %d\n", Handle<int>::S::n, h.make().v); }
