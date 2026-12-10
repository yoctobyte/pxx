// A qualifier naming a class template's own pattern (its injected name,
// `call_summary::symtab_removal` in call_summary<T *>, gcc symbol-summary.h)
// or a class nested in it (`allocation_object::get_data` in
// base_pool_allocator<T>::allocate, gcc alloc-pool.h) names the instance's
// member. The pattern's was referenced, undefined at link.
#include <stdio.h>
typedef void (*hook) (int, void *);
template <class T> struct base { hook h; base (hook h_) : h (h_) {} };
template <class T> class cs { cs (); };
template <class T> class cs <T *> : public base<T> {
public:
  cs () : base<T> (cs::removal) {}
  static void removal (int e, void *d);
  int n = 0;
};
template <typename T> void cs<T *>::removal (int e, void *d) { ((cs<T *> *) d)->n += e; }
template <class T> struct prim { int n = 0; void go () { prim::bump (this); } static void bump (prim *p) { p->n += 3; } };
template <typename T> class pool {
public:
  int take ();
private:
  struct obj { int id; union { char data[1]; long al; } u;
    static inline void *get_data (void *p) { return (void *) (((obj *) p)->u.data); } };
  obj o;
};
template <typename T> int pool<T>::take () { o.u.al = 0; o.u.data[0] = 7; char *d = (char *) obj::get_data (&o); return d[0]; }
int main () {
  cs<long *> c; c.h (5, &c); c.h (2, &c);
  prim<int> p; p.go ();
  pool<char> q;
  printf ("%d %d %d\n", c.n, p.n, q.take ());
  return 0;
}
