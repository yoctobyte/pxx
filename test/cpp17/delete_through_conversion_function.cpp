// delete of a class object that converts to a pointer through its
// conversion function ([expr.delete]/1: gcc tree-vect-loop.cc
// `delete first_loop_vinfo`, an opt_pointer_wrapper with operator T ()).
#include <stdio.h>
static int dtors;
struct vinfo { int k; ~vinfo () { dtors += k; } };
template <typename T> class opt_ptr { T m_p; public: opt_ptr (T p) : m_p (p) {} operator T () const { return m_p; } T operator-> () const { return m_p; } };
typedef opt_ptr<vinfo *> opt_vinfo;
int main () { opt_vinfo a (new vinfo{5}); int k = a->k; delete a; opt_vinfo b (nullptr); delete b; printf ("%d %d\n", k, dtors); return 0; }
