// `int a = g (); int g = 3;` in a function body: the call is to the
// function g, the local comes after it. The body's own locals sit in its
// function scope, where no position was checked (llvm Archive.cpp:
// `isThin ()` before `bool isThin = ...`).
#include <cstdio>
int g() { return 5; }
int h() { int a = g(); int g = 3; return a * 10 + g; }
struct S {
  int isThin() const { return 4; }
  int next() const { int t = isThin(); return t; }
  int next2() const { int t = this->isThin(); bool isThin = t > 2; return t * 10 + isThin; }
  int next3() const;
};
int S::next3() const { int t = isThin(); bool isThin = t > 2; return t * 10 + isThin; }
int main() { std::printf("%d %d %d %d\n", h(), S().next(), S().next2(), S().next3()); }
