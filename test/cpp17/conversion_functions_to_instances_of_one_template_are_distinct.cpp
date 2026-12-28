#include <cstdio>
struct E {}; struct St {}; struct MI {};
template <typename P, bool C = true> struct AR { bool inv; AR(bool i = false) : inv(i) {} AR(P) : inv(false) {} int tag() const; };
template <typename P, bool C> int AR<P, C>::tag() const { return sizeof(P) + (inv ? 100 : 0); }
using ER = AR<E *>; using SR = AR<St *>; using MR = AR<MI *>;
using DR = AR<int>;
struct DB {
  operator ER() const { return ER(true); }
  operator SR() const { return SR(true); }
  operator DR() const { return DR(true); }
  operator MR() const { return MR(true); }
};
ER f() { return DB(); }
SR g() { return DB(); }
MR h() { return DB(); }
DR k() { return DB(); }
int main() { std::printf("%d %d %d %d\n", f().tag(), g().tag(), h().tag(), k().tag()); }
