// A member a braced list leaves out is copy-initialized from {}: a class
// member runs its default constructor. pxx zeroed it unless a later member
// had a default member initializer: `struct T { int a; P p; }; T t{1};` left
// p.c 0, and a std::string member was an all-zero object (no SSO pointer).
#include <cstdio>
#include <string>
struct P { long c; P () : c (77) {} P (long x) : c (x) {} };
struct T { int a; P p; };
struct U { int a; std::string s; int b; };
struct In { int x; P p; };
struct O { int z; In in; };
static T g{4};
int main () {
  T t{1};
  U u{2};
  O o{3};
  T e{};
  u.s += "appended";
  printf ("%d %ld | %d %s %d | %d %d %ld | %d %ld | %d %ld\n", t.a, t.p.c, u.a, u.s.c_str (), u.b,
          o.z, o.in.x, o.in.p.c, e.a, e.p.c, g.a, g.p.c);
}
