// An alias template specialization as a parameter type, bound from a derived
// object (gcc rtl-ssa next_call_clobbers (insn_call_clobbers_tree &, ...)), and
// a member template whose trailing return type names a class member,
// declared in the class and defined out of line (gcc splay-tree-utils
// rooted_splay_tree::lookup, decltype (compare (m_root))).
#include <stdio.h>
template <typename N> struct acc { using node = N; };
template <typename A> struct wp : A { };
template <typename A> struct bst { typename A::node root; typename A::node operator-> () const { return root; } explicit operator bool () const { return root != nullptr; } };
template <typename A> struct rst : public bst<A> { bool splay_next () { return false; } };
template <typename A> using swp = rst<wp<A>>;
template <typename N> using dst = swp<acc<N>>;
struct note { int k; };
using ctree = dst<note *>;
struct ebb : public ctree { int extra; ebb *nx; };
struct ign { bool should (int) const { return false; } };
template <typename P> int nextc (ctree &t, int x, P p) { if (!t) return -1; return p.should (x) ? 0 : t->k + x; }
inline int nextc (ctree &t, int x) { return nextc (t, x, ign ()); }
template <typename P> int walk (ebb *g, P p) { int s = 0; for (ebb *e = g; e; e = e->nx) s += nextc (*e, 3, p); return s; }

template <typename N> struct tr { N m_root; template <typename C> auto lookup (C compare) -> decltype (compare (m_root)); };
template <typename N> template <typename C> auto tr<N>::lookup (C compare) -> decltype (compare (m_root)) { return compare (m_root); }
struct nd { int v; int value () const { return v; } };

int main ()
{
  note n{4}; ebb e; e.root = &n; e.nx = nullptr;
  printf ("%d %d\n", walk (&e, ign ()), nextc (e, 1));
  nd m{7}; tr<nd *> t{&m}; int off = 5;
  auto cmp = [&](nd *x) { return off - x->value (); };
  auto r = t.lookup (cmp);
  printf ("%d\n", r);
}
