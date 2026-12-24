// A global whose default initialization only zeroes it (a defaulted
// constexpr constructor, members `{}` / nullptr / 0) is constant-
// initialized ([basic.start.static]): no constructor runs at load time, so
// an initializer that ran earlier and used it keeps its effect. llvm's
// `static ManagedStatic<CommandLineParser> GlobalParser` was constructed
// again after other files had registered their options into it.
#include <atomic>
#include <cstdio>
#include <map>
class Base {
protected:
  mutable std::atomic<void *> Ptr{};
  mutable void (*Fn)(void *) = nullptr;
  mutable const Base *Next = nullptr;
  int zero = 0;
public:
  constexpr Base() = default;
  bool isConstructed() const { return Ptr != nullptr; }
};
template <class C> struct creator { static void *call() { return new C(); } };
template <class C, class Cr = creator<C>> class MS : public Base {
public:
  C *operator->() { if (!Ptr) Ptr = Cr::call(); return (C *)Ptr.load(); }
};
namespace { struct Parser { int n = 0; }; }
struct NonZero { int v = 5; };
struct UserCtor { int v; UserCtor() : v(9) {} };
struct Setter { Setter(); };
static Setter s;
static MS<Parser> GP;
static NonZero nz;
static UserCtor uc;
static std::map<int, int> m;
Setter::Setter() { GP->n = 7; }
int main() {
  m[1] = 2;
  bool c = GP.isConstructed();
  std::printf("%d %d %d %d %d\n", (int)c, GP->n, nz.v, uc.v, m[1]);
}
