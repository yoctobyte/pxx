// A call in a decltype whose callee is one non-template function and whose
// arguments depend on no type is resolved where the template is defined:
// g++ writes the callee as L_Z1fPKclE (its encoding inside the
// expression's substitutions, so the string literal after it is tlA1_S0_E),
// and with value-parameter operands only the whole decltype as the return
// type (decltype (g (I)) is i); with a type-dependent argument, g (T ()), the
// bare name stays. pxx wrote the bare name every time. Each instance is
// called here through g++'s name: the test links only if the names agree.
#include <cstdio>
int f(const char *, long) { return 3; }
int g(int) { return 4; }
template <typename T> decltype(f("", sizeof(T))) a1(T) { return 10; }
template <int I> decltype(g(I)) a2(int) { return 20 + I; }
template <typename T> decltype(g(T())) a3(T) { return 30; }
template int a1<int>(int);
template int a2<3>(int);
template int a3<int>(int);
int c1(int) __asm__("_Z2a1IiEDTclL_Z1fPKclEtlA1_S0_EstT_EES3_");
int c2(int) __asm__("_Z2a2ILi3EEii");
int c3(int) __asm__("_Z2a3IiEDTcl1gcvT__EEES0_");
int main() { std::printf("%d %d %d\n", c1(0), c2(0), c3(0)); }
