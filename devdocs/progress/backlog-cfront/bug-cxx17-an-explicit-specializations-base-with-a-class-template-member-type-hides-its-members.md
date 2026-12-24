# bug: an explicit specialization's base with a member type of a class template hides its members

Blocks 4 llvm units (`Dominators.h:274`, "expected `;` (at `nodes_begin`)"):
`GraphTraits<DominatorTree *> : GraphTraits<DomTreeNode *>`, and
`GraphTraits<DomTreeNode *> : DomTreeGraphTraitsBase<DomTreeNode, DomTreeNode::const_iterator>`.
82a5030468 made the derived class search the explicit specialization's scope,
not the primary's (CpFoundSpecScopeHook in CpLookupBases). That works unless
the specialization's own base has an argument that is a member type of a
class template not yet instantiated (here `SmallVector<...>::const_iterator`).
Then that base reads as dependent, its members are skipped, and the search
falls back to the primary GraphTraits, which has a NodeRef but no
nodes_iterator.

Repro (g++ prints 9):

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

What I tried, none of which fixed it (all reverted):
- CpMatchSpec before CxtFindInstance in CxtFoundSpecScope: no change.
- Inc(CpViaSpec) around the hook's recursive CpLookupBases: finds the pattern's
  N * unsubstituted ("member access on a non-class (N)"), and breaks the plain
  case too.
- the same as a fallback only after a failed normal search: still not found.
  The base type is probably not ctkSpecial (typename-dependent) at that point.

Next: see what CpArgsDependent / CtIsDependent say for
`Node::const_iterator` when Node is an alias of a non-dependent
NodeB<char>. That member type should resolve concretely (or be instantiated)
at the point it is written in a non-template context.
