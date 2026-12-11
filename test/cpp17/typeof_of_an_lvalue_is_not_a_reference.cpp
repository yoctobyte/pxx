// gcc's __typeof__ (e) is the type of e, never a reference: unlike
// decltype (e), an lvalue operand does not make it T&. pxx treated it as
// decltype, so the cast `(__typeof__ (*p)) w` became a reference bind, and
// pxx's own overflow builtins (built on that idiom) reported overflow and
// stored the address. gcc's ira-color.cc then gave every allocno priority
// INT_MAX and pxx-built cc1 chose different registers.
#include <cstdio>

template <typename T> static T twice (T v)
{
  __typeof__ (*(&v)) *p = &v;
  *p = (__typeof__ (*p)) (v * 2);
  return v;
}

int main ()
{
  int r = 5, &ref = r;
  long w = 12000;
  __typeof__ (*(&r)) a = (__typeof__ (*(&r))) w;   // int, a copy
  __typeof__ (ref) b = 7;                          // int, not int&
  b = 9;
  int prod;
  bool o1 = __builtin_smul_overflow (2, 6000, &prod);
  int big;
  bool o2 = __builtin_smul_overflow (1 << 20, 1 << 20, &big);
  std::printf ("%d %d %d %d %d %d %d %d\n", a, r, b, ref, prod, (int) o1, (int) o2, twice (21));
  return 0;
}
