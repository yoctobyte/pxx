#include <cstdio>
// a class template forward-declared, a typedef of its template-id and a
// member declared with it, then the template defined (another parameter
// name, a default) and the typedef redeclared as an alias of `<>`: one
// function (llvm Interpreter.h's gep_type_iterator before
// GetElementPtrTypeIterator.h's; executeGEPOperation was ambiguous)
struct Use { int v; };
struct User { using const_op_iterator = const Use *; };
template <typename T> class gen_iter;
typedef gen_iter<User::const_op_iterator> gep_iter;
struct Ctx { int k; };
struct Interp {
  int exec(int *base, gep_iter I, gep_iter E, Ctx &c);
  int visit(const Use *u, Ctx &c);
};
template <typename ItTy = User::const_op_iterator> class gen_iter {
  ItTy p = nullptr;
public:
  gen_iter() = default;
  explicit gen_iter(ItTy q) : p(q) {}
  int operator*() const { return p->v; }
};
using gep_iter = gen_iter<>;
int Interp::visit(const Use *u, Ctx &c) { int b = 5; return exec(&b, gep_iter(u), gep_iter(u + 1), c); }
int Interp::exec(int *base, gep_iter I, gep_iter E, Ctx &c) { return *base + *I + *E + c.k; }
int main() { Use u[2] = {{10}, {20}}; Ctx c{3}; Interp in; std::printf("%d\n", in.visit(u, c)); }
