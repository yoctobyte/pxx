// Lambdas in the main file inside member functions declared in a header
// (gcc's rtl-ssa/blocks.cc bb_info::print_full). The lambda's operator()
// was a root of the analysis because its token is in the main file, while
// the enclosing function's declaration token is in the header; analysed
// first, it read the capture table of a closure CxsLambda had not seen
// yet, and the compiler crashed.
#include <stdio.h>
#include "lam_header_member.h"
#define pp_indentation(PP) (PP)->indent
static void pp_string(printer *pp, const char *s) { printf("%d %s\n", pp->indent, s); }
static void pp_newline_and_indent(printer *pp, int n) { pp->indent += n; }
static void pp_insn(printer *pp, const insn_info *i) { printf("%d insn %d\n", pp->indent, i->uid); }

void bb_info::print_full(printer *pp) const {
  pp_string(pp, "basic block");
  auto print_insn = [pp](const char *header, const insn_info *insn) {
    pp_newline_and_indent(pp, 2);
    pp_string(pp, header);
    pp_newline_and_indent(pp, 2);
    if (insn)
      pp_insn(pp, insn);
    else
      pp_string(pp, "<uninitialized>");
    pp_indentation(pp) -= 4;
  };
  print_insn("head:", head_insn());
  print_insn("end:", nullptr);
}

int bb_info::sum_with(int k) const {
  int total = 0;
  auto add = [&](int v) { total += v * k; };
  for (int v : vals) add(v);
  auto self = [this] { return m_head.uid; };
  return total + self();
}

int main() {
  printer p{0};
  bb_info b;
  b.print_full(&p);
  printf("%d %d\n", p.indent, b.sum_with(10));
  return 0;
}
