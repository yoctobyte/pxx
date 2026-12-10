// Explicit instantiation definitions export what they name, used here or
// not: `template class X<A>;` every member function, `template void f (A);`
// the specialization (gcc rtlanal.cc generic_subrtx_iterator<...>,
// dumpfile.cc dump_dec<...>: the cc1 link had them undefined). main
// reaches them only by their symbol names, as another unit would.
#include <stdio.h>
template <typename T> struct iter { static int add (int n); int free_all (int k) const; T base; };
template <typename T> int iter<T>::add (int n) { return n + (int) sizeof (T); }
template <typename T> int iter<T>::free_all (int k) const { return k * 2; }
template class iter <char>;
template class iter <long>;
template <typename C> void dump_dec (C *out, const C &v) { *out = v + 1; }
template void dump_dec<int> (int *, const int &);
template void dump_dec (long *, const long &);
template <typename T> T twice (T v) { return v + v; }
template double twice (double);
extern int add_char (int) __asm__ ("_ZN4iterIcE3addEi");
extern int add_long (int) __asm__ ("_ZN4iterIlE3addEi");
extern double twice_d (double) __asm__ ("_Z5twiceIdET_S0_");
extern void dump_l (long *, const long &) __asm__ ("_Z8dump_decIlEvPT_RKS0_");
int main () { long out = 0; dump_l (&out, 41L); printf ("%d %d %g %ld\n", add_char (1), add_long (1), twice_d (1.5), out); return 0; }
