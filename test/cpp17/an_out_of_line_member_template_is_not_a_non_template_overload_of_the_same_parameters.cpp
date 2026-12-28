#include <cstdio>
template <typename To, typename From> struct CastInfo { static To *doCast(From *v) { return static_cast<To *>(const_cast<To *>(v)); } };
template <typename To, typename From> inline decltype(auto) cast(From *v) { return CastInfo<To, From>::doCast(v); }
template <typename T> struct Ref { T *p; Ref(T *q) : p(q) {} T *get() const { return p; } };
struct Ev {
  int k = 5;
  template <typename T> Ref<T> clone(int s) const;
  Ref<Ev> clone(int s) const { return clone<Ev>(s); }
};
template <typename T> Ref<T> Ev::clone(int s) const {
  if (s == 0) return cast<T>(this);
  T *c = new T(*static_cast<const T *>(this)); c->k = s; return c;
}
int main() { Ev e; std::printf("%d %d\n", e.clone(0).get()->k, e.clone(7).get()->k); }
