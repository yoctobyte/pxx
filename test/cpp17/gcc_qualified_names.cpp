// gcc source quirks: a constructor defined with a leading :: (wide-int.h),
// and a name before :: that a parameter of the same name hides from ordinary
// lookup but not from qualified lookup (wide-int-print.h)
#include <stdio.h>
namespace wi { struct S { int v; S(int a); int get() const; }; inline bool neg_p(int x) { return x < 0; } }
inline ::wi::S::S(int a) : v(a) {}
inline int ::wi::S::get() const { return v; }
static int f(int wi) { return wi::neg_p(wi) ? 1 : 0; }
int main() { wi::S s(4); printf("%d %d %d\n", s.get(), f(-3), f(2)); return 0; }
