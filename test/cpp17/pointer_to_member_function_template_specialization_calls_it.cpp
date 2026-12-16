#include <cstdio>
#include <utility>
struct S {
  int v[3] = {7, 8, 9};
  template <int I> int g() const { return v[I]; }
  int h0() const { return 1; }
  int h1() const { return 2; }
  int plain() const { int (S::*F[])() const = {&S::h0, &S::h1}; int s = 0; for (auto &f : F) s = s * 10 + (this->*f)(); return s; }
  int tmpl() const { int (S::*F[])() const = {&S::g<2>, &S::g<0>}; int s = 0; for (auto &f : F) s = s * 10 + (this->*f)(); return s; }
  template <int... N> int pack() const { int (S::*F[])() const = {&S::g<N>...}; int s = 0; for (auto &f : F) s = s * 10 + (this->*f)(); return s; }
  int one() const { int (S::*f)() const = &S::g<1>; return (this->*f)(); }
};
int main() { S s; std::printf("%d\n", s.plain()); std::printf("%d\n", s.one()); std::printf("%d\n", s.tmpl()); std::printf("%d\n", s.pack<1, 2>()); }
