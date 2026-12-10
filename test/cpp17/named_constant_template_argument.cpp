// equal to g++: a named constant (const, constexpr, enumerator, or an expression of
// one) as a non-type template argument sizes the instance's arrays. gcc genrecog's
// auto_vec<parameter, MAX_PATTERN_PARAMS> had m_data[0] and its locals overlapped.
#include <cstdio>
#include <cstddef>
static const unsigned int MAXP = 5;
constexpr unsigned int MAXC = 5;
enum { MAXE = 5 };
template <size_t N> struct A { int m[N]; };
template <size_t N = 0> struct B { int m[N]; };
template <class T, size_t N> struct C { T m[N]; };
template <int N> struct D { int m[N]; };
int main () { std::printf ("%zu %zu %zu %zu %zu %zu %zu %zu\n", sizeof (A <MAXP>), sizeof (A <MAXC>), sizeof (A <MAXE>), sizeof (B <MAXP>), sizeof (C <int, MAXP>), sizeof (D <MAXP>), sizeof (A <MAXP + 0>), sizeof (A <5>)); return 0; }
