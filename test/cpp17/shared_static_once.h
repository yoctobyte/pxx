// shared_static_once_a.cpp / _b.cpp: one definition for the program, used
// from two objects, is constructed once (g++'s guard variable _ZGV).
#include <cstdio>
struct Counted {
  static int built;
  int v;
  Counted(int x = 42) : v(x) { built++; }
};
struct Holder { static inline Counted inl; };
template <typename T> struct THolder { static Counted tm; };
template <typename T> Counted THolder<T>::tm;
