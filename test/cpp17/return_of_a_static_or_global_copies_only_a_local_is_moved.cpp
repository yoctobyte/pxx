// Only a returned name of automatic storage (a local, a parameter) is
// implicitly moved ([class.copy.elision]/3). A static local, a
// namespace-scope variable or a static data member is copied and keeps
// its value. The shape of llvm vfs::getRealFileSystem: `static
// IntrusiveRefCntPtr<FileSystem> FS (...); return FS;`.
#include <cstdio>
#include <memory>
#include <utility>
struct P {
  int *v = nullptr; int moves = 0, copies = 0;
  P() = default;
  explicit P(int x) : v(new int(x)) {}
  P(const P &o) : v(o.v ? new int(*o.v) : nullptr), copies(o.copies + 1) {}
  P(P &&o) : v(o.v), moves(o.moves + 1) { o.v = nullptr; }
  ~P() { delete v; }
};
P G(1);
struct H { static P S; };
P H::S(2);
P fromStatic() { static P s(3); return s; }
P fromGlobal() { return G; }
P fromMember() { return H::S; }
P fromLocal() { P l(4); return l; }
P fromParam(P p) { return p; }
std::unique_ptr<int> uniq() { auto u = std::make_unique<int>(5); return u; }
int main() {
  P a = fromStatic(), b = fromStatic();
  P c = fromGlobal(), d = fromMember();
  P e = fromLocal(), f = fromParam(P(6));
  std::printf("%d %d %d %d %d %d %d\n", *a.v, *b.v, *c.v, *d.v, *e.v, *f.v, *uniq());
  std::printf("%d %d %d %d %d\n", (int)(G.v != nullptr), (int)(H::S.v != nullptr), b.copies, c.copies, f.moves > 0);
}
