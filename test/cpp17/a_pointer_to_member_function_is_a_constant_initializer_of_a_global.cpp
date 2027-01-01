// Pointers to member functions as constant initializers of globals: a
// plain global, a class template specialization's static member defined
// out of line (llvm ScalarEvolution's ExtendOpTraits<...>::GetExtendExpr),
// a virtual member, and a table of them.
struct S {
  int k;
  int get(int a) { return a + k; }
  int twice(int a) { return 2 * a + k; }
  virtual int v(int a) { return a - k; }
  virtual ~S() {}
};
struct D : S { int v(int a) override { return a * 10; } };
struct B { typedef int (S::*Fn)(int); };
template <typename T> struct Tr;
template <> struct Tr<int> : public B { static const Fn F; };
const B::Fn Tr<int>::F = &S::get;
int (S::*gl)(int) = &S::twice;
int (S::*gv)(int) = &S::v;
struct Row { const char *name; int (S::*fn)(int); };
static const Row rows[] = { { "get", &S::get }, { "twice", &S::twice }, { "v", &S::v } };
int main() {
  S s; s.k = 3;
  D d; d.k = 1;
  int r = 0;
  if ((s.*Tr<int>::F)(4) != 7) r |= 1;
  if ((s.*gl)(2) != 7) r |= 2;
  if ((s.*gv)(5) != 2 || (d.*gv)(5) != 50) r |= 4;
  int sum = 0;
  for (const Row &w : rows) sum += (s.*w.fn)(1);
  if (sum != 4 + 5 + -2) r |= 8;
  return r;
}
