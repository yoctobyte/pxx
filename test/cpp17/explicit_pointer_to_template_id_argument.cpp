// An explicit template argument that is a pointer to a template-id
// (traverse<vec<const T *> *, f> (&v)): the parameter typed Arg stayed
// vec<...> * as written and matched no pointer to the instance; gcc
// hash_map::traverse in ipa-devirt, ipa-inline-transform, var-tracking.
#include <stdio.h>
typedef struct node *tree;
struct node { int v; };
template <class K> struct dtraits { typedef K key_type; };
template <class T> struct vec { T a[4]; int n = 0; };
template <class K, class V, class Traits = dtraits<K> >
struct hmap {
  K k[2]; V v[2]; int n = 0;
  template <typename Arg, bool (*f) (const typename Traits::key_type &, const V &, Arg)>
  void traverse (Arg a) const { for (int i = 0; i < n; i++) if (!f (k[i], v[i], a)) break; }
  template <typename Arg, bool (*f) (const typename Traits::key_type &, V *, Arg)>
  void traverse (Arg a) const { for (int i = 0; i < n; i++) if (!f (k[i], (V *) &v[i], a)) break; }
};
struct dwc { int c; };
bool add_dw (const tree &key, const dwc &value, vec<const dwc *> *vv) { vv->a[vv->n++] = &value; return true; }
struct rec { hmap<tree, dwc> dw; };
rec *recs;
int main () {
  node n1 { 1 }; rec r; recs = &r; r.dw.k[0] = &n1; r.dw.v[0].c = 7; r.dw.n = 1;
  vec<const dwc *> out;
  recs->dw.traverse <vec<const dwc *> *, add_dw> (&out);
  printf ("%d %d\n", out.n, out.a[0]->c);
}
