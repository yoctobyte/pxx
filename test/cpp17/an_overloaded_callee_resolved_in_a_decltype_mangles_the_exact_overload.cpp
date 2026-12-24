// The callee of a call in a decltype, overloaded: g++ resolves it when the
// arguments' types pick one overload exactly, and writes that function
// (`decltype (h (sizeof (T)))` with h(int) and h(unsigned long) is
// cl L_Z1hmE ...). A function declared and then defined is one function.
// Each instance is called through g++'s name: the test links only if the
// names agree.
#include <cstdio>
int h(int) { return 5; }
int h(unsigned long) { return 6; }
int k(const char *, int);
int k(const char *s, int i) { return s[0] + i; }
template <typename T> decltype(h(sizeof(T))) a4(T) { return 40; }
template <typename T> decltype(h(0)) a5(T) { return 50; }
template <typename T> decltype(k("x", sizeof(T))) a6(T) { return 60; }
template int a4<int>(int);
template int a5<int>(int);
template int a6<int>(int);
int c4(int) __asm__("_Z2a4IiEDTclL_Z1hmEstT_EES0_");
int c5(int) __asm__("_Z2a5IiEiT_");
int c6(int) __asm__("_Z2a6IiEDTclL_Z1kPKciEtlA2_S0_LS0_120EEstT_EES3_");
int main() { std::printf("%d %d %d\n", c4(0), c5(0), c6(0)); }
