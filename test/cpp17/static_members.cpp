#include <stdio.h>
// static data members of class template instances: an initializer the
// emitter cannot fold runs before main (it used to be emitted after main and
// refused); a member is found through an alias template or a typedef of a
// specialization, in the instance, never in the pattern
template <class T> struct tr {
  static const bool sg = (T)(-1) < 0;
  static const T mx = sg ? (T)1 : (T)2;
  static const int dg = sizeof(T) * 8 - sg;
  static int k;
};
template <class T> int tr<T>::k = 7;
template <class T> using itr = tr<T>;
typedef tr<unsigned long> tul;
template <class T> int bits() { return itr<T>::dg; }
int main() {
  printf("%d %d %d\n", (int)tr<int>::sg, (int)tr<unsigned>::sg, (int)tr<int>::mx);
  printf("%d %d %d %d\n", itr<unsigned long>::dg, tul::dg, bits<short>(), tr<char>::k);
  return 0;
}
