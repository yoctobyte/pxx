// equal to g++: a partial specialization written without the primary's
// defaulted argument (C<T *> of C<T, U = void>) matches
#include <stdio.h>
template <class T, class U = void> struct C { static const int v = 1; };
template <class T> struct C <T *> { static const int v = 3; };
int main () { printf ("%d %d\n", C <char *>::v, C <char *, int>::v); return 0; }
