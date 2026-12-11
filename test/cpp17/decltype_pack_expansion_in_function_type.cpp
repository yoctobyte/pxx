// equal to g++: decltype(e)... in a function type expands over the pack e names.
// gcc recog.h's insn_gen_fn::operator() casts its stored function to
// rtx_insn *(*) (decltype ((void) args, NULL_RTX)...); with the expansion left one int
// parameter, the pointer arguments were cut to 32 bits (cc1 crashed in gen_movsi).
#include <cstdio>
struct rtx_def { int code; };
typedef rtx_def *rtx;
struct rtx_insn : rtx_def { };
#define NULL_RTX (rtx) 0
struct insn_gen_fn
{
  typedef void (*stored_funcptr) (void);
  template<typename ...Ts>
  rtx_insn *operator() (Ts... args) const
  {
    typedef rtx_insn *(*funcptr) (decltype ((void) args, NULL_RTX)...);
    return ((funcptr) func) (args...);
  }
  stored_funcptr func;
};
static rtx_insn the;
static rtx_def *ex, *ey;
static rtx_insn *gen_movsi (rtx a, rtx b)
{
  std::printf ("%d %d %d\n", a->code, b->code, a == ex && b == ey);
  return &the;
}
static rtx_insn *gen_three (rtx a, rtx b, rtx c) { return a == ex && b == ey && c == 0 ? &the : 0; }
template <typename... Ts> static int count (Ts... args) { typedef int (*f) (decltype (args)...); return sizeof (f) + (int) sizeof... (Ts); }
int main ()
{
  rtx_def x { 7 }, y { 9 };   // on the stack: addresses above 4 GB
  ex = &x; ey = &y;
  insn_gen_fn g { (insn_gen_fn::stored_funcptr) gen_movsi };
  insn_gen_fn h { (insn_gen_fn::stored_funcptr) gen_three };
  std::printf ("%d %d %d\n", g (&x, &y) == &the, h (&x, &y, NULL_RTX) == &the, count (1, 2.0, 'c'));
  return 0;
}
