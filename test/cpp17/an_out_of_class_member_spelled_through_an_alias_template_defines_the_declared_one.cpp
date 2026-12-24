// An out-of-class definition of a class template's member whose parameter
// is spelled through an alias template (DomTreeBase<BlockT>, an alias of
// DominatorTreeBase<BlockT, false>) defines the member the class declared,
// spelled without it: it made a second overload, and the call was
// ambiguous (llvm LoopInfoTest.cpp's LI.analyze (DT), GenericLoopInfoImpl.h).
#include <cstdio>
template <class N, bool Post> struct TreeBase { int n = Post ? 2 : 1; };
template <class N> using FwdTree = TreeBase<N, false>;
template <class B, class L> struct InfoBase {
  int seen = 0;
  void analyze(const TreeBase<B, false> &t);
};
template <class B, class L> void InfoBase<B, L>::analyze(const FwdTree<B> &t) { seen = t.n + 40; }
struct Block {}; struct Loop {};
struct Info : InfoBase<Block, Loop> {};
int main() { TreeBase<Block, false> t; Info li; li.analyze(t); std::printf("%d\n", li.seen); }
