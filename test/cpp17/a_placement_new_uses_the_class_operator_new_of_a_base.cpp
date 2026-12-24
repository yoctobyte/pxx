// new (M) C (n) with a base's protected `operator new (size_t, Marker)`,
// from a friend class template: the class's own placement operator new is
// looked up first ([expr.new]/12). Only the global ones were (llvm
// ConstantsContext.h's new (AllocMarker) ConstantClass (...)).
#include <cstdio>
#include <cstdlib>
#include <new>
template <class C> struct Key;
struct User {
protected:
  void *operator new(size_t) = delete;
  struct Marker { const unsigned N; };
  void *operator new(size_t S, Marker m) { std::printf("new %u\n", m.N); return std::malloc(S); }
  User(int v) : v(v) {}
public:
  void operator delete(void *p) { std::free(p); }
  int v;
};
struct Agg : User { protected: Agg(int v) : User(v) {} };
struct Arr final : Agg {
  friend struct Key<Arr>;
  Arr(int v) : Agg(v) {}
};
template <class C> struct Key {
  int n;
  C *create() const { User::Marker M{unsigned(n)}; return new (M) C(n * 10); }
};
int main() { Key<Arr> k{3}; Arr *a = k.create(); std::printf("%d\n", a->v); delete a; }
