// equal to g++: an explicit specialization whose argument is a class
// template-id (`template <> struct int_traits <rtx_mode_t>`, rtx_mode_t =
// std::pair<rtx, machine_mode>, gcc rtl.h) is chosen for that instance
#include <stdio.h>
template <typename A, typename B> struct P2 { A first; B second; };
enum E { E0, E3 = 3 };
template <typename T> struct tr;
template <> struct tr <P2 <int, int> > { static int f () { return 1; } };
template <> struct tr <P2 <int *, int> > { static int f () { return 2; } };
template <> struct tr <P2 <int, E> > { static int f () { return 3; } };
template <> struct tr <int *> { static int f () { return 4; } };
template <typename T> int g (const T &) { return tr <T>::f (); }
int main () { P2<int, int> a; P2<int *, int> b; P2<int, E> c; int *p = 0;
  printf ("%d %d %d %d %d\n", tr <P2 <int, int> >::f (), g (a), g (b), g (c), g (p)); return 0; }
