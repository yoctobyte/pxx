#include <stdio.h>
// explicit instantiation declarations (libstdc++: extern template ostream&
// endl(ostream&)) are not overloads of their own; the call deduces the
// template, and the instantiation comes from here
template <class T> T twice(T x) { return x + x; }
extern template int twice<int>(int);
extern template double twice(double);
template int twice<int>(int);
template double twice(double);
template long twice<long>(long);
int main() { printf("%d %g %ld\n", twice(3), twice(1.5), twice(4L)); return 0; }
