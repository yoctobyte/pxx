// equal to g++: a variable template's explicit and partial specializations
// give its value (they were ignored: every idx<...> was the primary's 1)
#include <stdio.h>
template <class T, class U = void> constexpr int idx = 1;
template <> constexpr int idx <int> = 2;
template <class T> constexpr int idx <T *> = 3;
template <class T> constexpr int idx <T, int> = 4;
int main () { printf ("%d %d %d %d %d\n", idx <long>, idx <int>, idx <char *>, idx <char, int>, idx <long *, int>); return 0; }
