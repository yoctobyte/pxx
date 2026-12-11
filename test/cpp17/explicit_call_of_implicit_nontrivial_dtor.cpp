// An explicit destructor call p->~T () on a class whose destructor is
// implicit but non-trivial (a base or member has one) runs it. pxx treated
// every class without a declared destructor as a pseudo-destructor call and
// emitted nothing. gcc's ggc_delete does `ptr->~T ()` on ipa_edge_args_sum_t,
// whose base ~call_summary unregisters a removal hook; skipped, the hook
// fired on freed memory and pxx-built cc1 crashed on any input with a call.
#include <cstdio>
#include <cstdlib>
#include <new>

static int n = 0;

struct hook_owner { int id; hook_owner () : id (1) { } virtual ~hook_owner () { n += id; } };
struct summary : hook_owner { int y; };              // implicit, non-trivial
struct holder { hook_owner h[2]; int z; };           // member array with dtors
struct declared : hook_owner { ~declared () { n += 10; } };
struct trivial { int a; };

template <typename T> static void gc_delete (T *p) { p->~T (); std::free (p); }
template <typename T> static T *gc_new () { return new (std::malloc (sizeof (T))) T (); }

int main ()
{
  gc_delete (gc_new<summary> ());
  int a = n; n = 0;
  gc_delete (gc_new<holder> ());
  int b = n; n = 0;
  gc_delete (gc_new<declared> ());
  int c = n; n = 0;
  gc_delete (gc_new<trivial> ());
  int i = 5;
  typedef int I;
  i.~I ();
  summary s;
  s.~summary ();
  new (&s) summary ();
  std::printf ("%d %d %d %d %d\n", a, b, c, n, i);
  return 0;
}
