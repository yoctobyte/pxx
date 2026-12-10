// equal to g++: a pack expansion base-specifier and a pack using-declaration
// (using b1<T>::f...;) give one base and one using per element
#include <stdio.h>
template <class T> struct b1 { static int f (T) { return (int) sizeof (T); } };
template <class... T> struct S : b1 <T>... { using b1 <T>::f...; };
template <class T> struct m1 { int g (T) { return (int) sizeof (T) + 100; } };
template <class... T> struct M : m1 <T>... { using m1 <T>::g...; };
int main () { M <char, double> m;
  printf ("%d %d %d %d\n", S <char, double>::f (2.5), S <char, double>::f ('c'), m.g (1.0), m.g ('x')); return 0; }
