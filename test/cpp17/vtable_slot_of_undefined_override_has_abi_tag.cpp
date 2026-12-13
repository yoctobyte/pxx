// A virtual function declared but not defined in this unit, whose return
// type is a never-instantiated specialization using std::string: its
// vtable slot must carry the implicit B5cxx11 tag its own symbol has
// (_ZNK1D4FindB5cxx11Ei). The slot was _ZNK1D4FindEi, undefined at link
// (cmake's cmExport*Generator::FindExportInfo).
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
struct B {
  virtual std::pair<std::vector<std::string>, std::string> Find (int) const = 0;
  virtual void key ();
  virtual ~B () {}
};
void B::key () {}
struct D : B {
  void key () override;
  std::pair<std::vector<std::string>, std::string> Find (int) const override;
};
void D::key () {}
D *make ();
int main () {
  B *b = make ();
  auto r = b->Find (3);
  printf ("%d %s %s\n", (int) r.first.size (), r.first[0].c_str (), r.second.c_str ());
  delete b;
}
// "Another unit" with the definition; after the vtable was emitted above.
std::pair<std::vector<std::string>, std::string> D::Find (int n) const {
  return { std::vector<std::string> (n, "x"), "y" };
}
D *make () { return new D; }
