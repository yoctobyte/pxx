// An out-of-line definition spelling a parameter as the template-id
// (OptionValue<unsigned>) defines the member declared with a member alias
// inherited from a base template instance (`OptVal`, basic_parser<D>'s
// `using OptVal = OptionValue<D>`). The declaration kept the parameter as
// typename basic_parser<unsigned>::OptVal, so the two did not match, the
// definition was a second function, and every call was ambiguous: llvm
// CommandLine.cpp's parser<unsigned>::printOptionDiff (CommandLine.h:1243).
#include <stdio.h>
template <class D> struct OptionValue { D v; };
struct impl { int w = 1; };
template <class D> struct basic_parser : impl {
  using OptVal = OptionValue<D>;
  using Pair = OptionValue<OptionValue<D>>;
};
template <class D> struct parser;
template <> struct parser<unsigned> : basic_parser<unsigned> {
  int diff (unsigned V, OptVal Default) const;
  int nest (Pair p);
  int diff (int V, OptVal Default) const { return 100 + V + (int) Default.v; }
};
int parser<unsigned>::diff (unsigned V, OptionValue<unsigned> D) const { return (int) V + (int) D.v + w; }
int parser<unsigned>::nest (OptionValue<OptionValue<unsigned>> p) { return (int) p.v.v * 2; }
template <class P, class V> int call (const P &p, const V &v, OptionValue<unsigned> o) { return p.diff (v, o); }
int main () {
  parser<unsigned> p;
  OptionValue<unsigned> o{5};
  OptionValue<OptionValue<unsigned>> pp{{6}};
  unsigned x = 3;
  printf ("%d %d %d %d\n", p.diff (x, o), call (p, x, o), p.diff (2, o), p.nest (pp));
}
