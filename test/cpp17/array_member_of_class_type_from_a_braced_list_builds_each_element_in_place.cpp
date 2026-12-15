#include <array>
#include <cstdio>
#include <string>
struct A2 { std::string e[2]; };
struct A3 { int n; std::string e[3]; };
static const A2 G1 = {{ "BOOL", "PATH" }};
static const std::array<std::string, 3> G2 = {{ "BOOL", "PATH", "a string longer than the sso buffer" }};
static const std::array<std::string, 2> G3 = { "x", "y" };
struct P { std::string k; int z; };
struct Q { P p[3]; std::string m[2][2]; };
static Q G5 = { { { "pa", 1 }, { "a pb string longer than the sso buffer", 2 } }, { { "m00", "m01" }, { "a m10 string longer than the sso buffer" } } };
static A3 G4 = { 7, { "one", "a string longer than the sso buffer too" } };
int main() {
  A2 l1 = {{ "loc", "a local string longer than the sso buffer" }};
  std::array<std::string, 3> l2 = { "p", "q" };
  A3 l3 = { 1, { "r" } };
  std::printf("%s %s|", G1.e[0].c_str(), G1.e[1].c_str());
  for (auto const &s : G2) std::printf("%s,", s.c_str());
  std::printf("%s %s|%d %s %s [%s]|", G3[0].c_str(), G3[1].c_str(), G4.n, G4.e[0].c_str(), G4.e[1].c_str(), G4.e[2].c_str());
  std::printf("%s %s|%s %s [%s]|%d %s [%s]\n", l1.e[0].c_str(), l1.e[1].c_str(), l2[0].c_str(), l2[1].c_str(), l2[2].c_str(), l3.n, l3.e[0].c_str(), l3.e[1].c_str());
  Q l4 = { { { "la", 3 } }, { { "n00" }, { "n10", "n11" } } };
  std::printf("%s %d %s %d [%s] %s %s %s [%s]|", G5.p[0].k.c_str(), G5.p[0].z, G5.p[1].k.c_str(), G5.p[1].z, G5.p[2].k.c_str(), G5.m[0][0].c_str(), G5.m[0][1].c_str(), G5.m[1][0].c_str(), G5.m[1][1].c_str());
  std::printf("%s %d [%s] %s [%s] %s %s\n", l4.p[0].k.c_str(), l4.p[0].z, l4.p[1].k.c_str(), l4.m[0][0].c_str(), l4.m[0][1].c_str(), l4.m[1][0].c_str(), l4.m[1][1].c_str());
  return 0;
}
