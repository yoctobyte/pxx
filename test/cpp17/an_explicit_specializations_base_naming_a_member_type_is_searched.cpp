// template <> struct GT<Node *> : Base<Node, Node::const_iterator>, Node an
// alias of a class template's specialization: the base reads as dependent
// (a member type of a specialization not made yet), but an explicit
// specialization has no dependent bases. It was skipped, and GT<Tree *> :
// GT<Node *> found no nodes_iterator (llvm Dominators.h:274).
#include <vector>
#include <cstdio>
template <class G> struct GT { using NodeRef = typename G::UnknownGraphTypeError; };
template <class G> struct Inv { G g; };
template <class T> struct GT<Inv<Inv<T>>> : GT<T> {};
template <class N, class It> struct Base { using NodeRef = N *; using nodes_iterator = N *; static NodeRef getEntryNode(NodeRef n) { return n; } };
template <class B> struct NodeB { int v; std::vector<NodeB *> ch; using const_iterator = typename std::vector<NodeB *>::const_iterator; };
using Node = NodeB<char>;
struct Tree { Node root; Node *getRootNode() { return &root; } };
template <> struct GT<Node *> : public Base<Node, Node::const_iterator> {};
template <> struct GT<Tree *> : public GT<Node *> {
  static NodeRef getEntryNode(Tree *t) { return t->getRootNode(); }
  static nodes_iterator nodes_begin(Tree *t) { return getEntryNode(t); }
};
int main() { Tree t{{9}}; std::printf("%d\n", GT<Tree *>::nodes_begin(&t)->v); }
