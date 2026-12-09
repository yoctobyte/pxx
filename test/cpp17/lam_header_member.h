// for lam_header_member.cpp: the class is declared here, its member
// functions are defined (with lambdas in them) in the main file
struct printer { int indent; };
struct insn_info { int uid; };
class bb_info {
public:
  void print_full(printer *pp) const;
  int sum_with(int k) const;
  const insn_info *head_insn() const { return &m_head; }
  insn_info m_head{5};
  int vals[3] = {1, 2, 3};
};
