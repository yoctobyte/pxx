// A base class template's trailing return type over its own parameters,
// decltype (node->m_children[index]) &, resolves when the class is
// instantiated as a base of another template. pxx left it unresolved and
// emitted int: the accessor returned the address of a temporary, every
// child link of gcc's rtl-ssa splay trees was garbage, and pxx-built cc1
// crashed in late_combine and fwprop2 at -O2.
#include <cstdio>
struct nd { int key; nd *m_children[2]; nd *m_parent; };
template<typename Node> class dacc { public: using node_type = Node;
  static auto child (node_type node, unsigned int index) -> decltype (node->m_children[index]) & { return node->m_children[index]; } };
template<typename Node> class daccp : public dacc<Node> { public: using node_type = Node;
  static auto parent (node_type node) -> decltype (node->m_parent) & { return node->m_parent; } };
template<typename Base> class awp : public Base { public: using typename Base::node_type;
  static void set_parent (node_type node, node_type p) { Base::parent (node) = p; } };
template<typename Accessors> class bst { public: using node_type = typename Accessors::node_type;
  static node_type get_child (node_type node, unsigned int index) { return Accessors::child (node, index); }
  static void set_child (node_type node, unsigned int index, node_type c) { Accessors::child (node, index) = c; } };
typedef bst<awp<daccp<nd *> > > T;
int main () { nd a = {1, {0, 0}, 0}, b = {2, {0, 0}, 0};
  T::set_child (&a, 1, &b); nd *g = T::get_child (&a, 1);
  std::printf ("%d %d\n", a.m_children[1] ? a.m_children[1]->key : -1, g ? g->key : -1); return 0; }
