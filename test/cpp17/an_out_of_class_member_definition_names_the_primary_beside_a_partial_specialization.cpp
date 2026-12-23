// g++: 7 9. The definition of Nd<N, T>::hits went into Nd<0, T>, and the
// primary instance read 0 (class_template_instances_are_found_again_...: a
// link error once a declared-only instance member became an external reference)
#include <cstdio>
template <int N, class T> struct Nd { static int hits; };
template <class T> struct Nd<0, T> { static int hits; };
template <int N, class T> int Nd<N, T>::hits = 7;
template <class T> int Nd<0, T>::hits = 9;
int main () { std::printf ("%d %d\n", Nd<3, int>::hits, Nd<0, int>::hits); }
