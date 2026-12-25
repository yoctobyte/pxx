// The specialization's base names NB<int>::const_iterator before NB<int>
// is instantiated. A lookup of NodeRef through that base must still find
// GTBase's, so po's default argument completes and its operator== takes
// the instance itself (llvm's po_iterator<DominatorTree *> over
// GraphTraits<DomTreeNode *> : DomTreeGraphTraitsBase<DomTreeNode,
// DomTreeNode::const_iterator>; EarlyIfConversion.cpp's range-for over
// post_order had "no viable function for operator!=").
#include <cstdio>
template <class T, unsigned N> struct PSet { T a[N]; };
template <class G> struct GT;
template <class T> struct NB { using const_iterator = NB **; int v; };
using Node = NB<int>;
template <class N, class CI> struct GTBase { using NodeRef = N *; using ChildIteratorType = CI; };
template <> struct GT<Node *> : GTBase<Node, Node::const_iterator> {};
template <class G, class S = PSet<typename GT<G>::NodeRef, 8>>
struct po {
  int k = 0;
  bool operator==(const po &x) const { return k == x.k; }
};
using P = po<Node *>;
int main() { P a, b; b.k = 1; std::printf("%d %d\n", a == b, a == a); }
