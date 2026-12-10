// Static data members: one defined out of class without an initializer
// (`int *C::ptr;`) is this file's definition even when the file never uses
// it (it was not emitted at all); one initialized in its class, or a class
// template instance's, is local to every object that uses it (it was
// exported, and gcc's genmatch link found pointer_hash<...>::empty_zero_p
// defined twice). main reaches C::ptr through an asm label.
#include <stdio.h>
struct C { static int counter; static const int lim = 4; static int *ptr; };
int C::counter = 3;
int *C::ptr;
template <typename T> struct ph { static const bool empty_zero_p = true; };
extern int *seen_ptr __asm__ ("_ZN1C3ptrE");
int main () { static int v = 9; seen_ptr = &v;
  printf ("%d %d %d\n", C::counter + C::lim, *seen_ptr, (int) ph<int>::empty_zero_p); return 0; }
