// decltype of a cast written with parentheses to a type that is not
// dependent, its operands naming value parameters only, is that type in
// g++'s mangling: decltype (P ("ab", I)) is 1P, decltype (int (I)) i,
// decltype (static_cast<long> (I)) l. pxx wrote DTcv...E, so such a
// template did not link against a g++ object. A braced P{...} and an operand
// naming a type (sizeof (T)) keep DT. Each instance is called here through
// g++'s name: the test links only if the names agree.
#include <cstdio>
struct P { int v; P(const char *s, int i) : v(s[0] + i) {} };
template <int... I> struct Seq {};
template <int I> decltype(P("ab", I)) q1(Seq<I>) { return P("ab", I); }
template <int I> decltype(int(I)) q2(Seq<I>) { return I * 2; }
template <int I> decltype(static_cast<long>(I)) q3(Seq<I>) { return I * 3; }
template <int I> decltype(P{"ab", I}) q4(Seq<I>) { return P("ab", I + 1); }
template <class T> decltype(P("ab", sizeof(T))) q5(T) { return P("ab", 2); }
template P q1<4>(Seq<4>);
template int q2<4>(Seq<4>);
template long q3<4>(Seq<4>);
template P q4<4>(Seq<4>);
template P q5<int>(int);
P g1(Seq<4>) __asm__("_Z2q1ILi4EE1P3SeqIJXT_EEE");
int g2(Seq<4>) __asm__("_Z2q2ILi4EEi3SeqIJXT_EEE");
long g3(Seq<4>) __asm__("_Z2q3ILi4EEl3SeqIJXT_EEE");
P g4(Seq<4>) __asm__("_Z2q4ILi4EEDTtl1PtlA3_KcLS1_97ELS1_98EET_EE3SeqIJXT_EEE");
P g5(int) __asm__("_Z2q5IiEDTcv1P_tlA3_KcLS1_97ELS1_98EEstT_EES3_");
int main() { std::printf("%d %d %ld %d %d\n", g1(Seq<4>{}).v, g2(Seq<4>{}), g3(Seq<4>{}), g4(Seq<4>{}).v, g5(0).v); }
