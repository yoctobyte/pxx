#include <cstdio>
// a class nested two levels in a class template, named through a
// concrete template-id: the instance's, with the outer argument
// (Ret<Info>::Plain::Inner was the pattern's Inner, its x of type R)
struct Info { int n = 2; };
template <class R> struct Ret {
  struct Plain { R y; struct Inner { R x; }; enum class K { A = 3 }; };
};
int main() {
  Info i;
  i.n = 7;
  Ret<Info>::Plain::Inner q{i};
  Ret<Info>::Plain::Inner r;
  r.x = q.x;
  std::printf("%d %d %d\n", q.x.n, r.x.n, (int)Ret<Info>::Plain::K::A);
}
