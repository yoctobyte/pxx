// Three gaps llvm's ArrayRef and Option's arg_iterator hit:
// - a member constructor template of a class template over a template
//   instance (AR<EA<int>>(PA)) kept the unresolved EA<int> in its
//   `const T (&)[N]` parameter, and no argument matched it;
// - a braced list for a reference-to-array parameter was not viable
//   (more than one element), and for a constructor not converted at all;
// - its temporary array was assigned (`t = (int [2]){5, 6}`), which C
//   cannot do: it is copied now.
#include <cstddef>
#include <cstdio>
template <typename T> struct AR {
  const T *Data = nullptr; size_t Length = 0;
  AR(const T &One) : Data(&One), Length(1) {}
  template <size_t N> constexpr AR(const T (&Arr)[N]) : Data(Arr), Length(N) {}
};
template <typename T> AR(const T &) -> AR<T>;
template <typename T, size_t N> AR(const T (&)[N]) -> AR<T>;
template <typename T> struct EA { const char *Name; T Value; };
template <typename T> struct EE { const char *Name; T Value; constexpr EE(const char *N, T V) : Name(N), Value(V) {} };
static const EA<int> PA[] = { {"A", 1}, {"B", 2} };
static const EE<int> PE[] = { {"A", 1}, {"B", 2}, {"C", 3} };
struct Id { unsigned v = 0; Id() = default; Id(unsigned x) : v(x) {} };
unsigned f(const Id (&ids)[2]) { return ids[0].v + ids[1].v; }
unsigned g(const int (&ids)[2]) { return ids[0] + ids[1]; }
struct S { unsigned s; S(int, const Id (&ids)[2]) : s(ids[0].v * 10 + ids[1].v) {} };
template <unsigned N> struct It {
  Id Ids[N ? N : 1];
  It(int, const Id (&ids)[N ? N : 1] = {}) { for (unsigned i = 0; i != N; ++i) Ids[i] = ids[i]; }
};
template <typename... T> It<sizeof...(T)> mk(T... t) { using I = It<sizeof...(T)>; return I(1, {Id(t)...}); }
int main() {
  It<2> x(1, {Id(3), Id(4)});
  It<0> z(1);
  auto y = mk(5u, 6u);
  std::printf("%zu %zu %zu %u %u %u\n", AR<EA<int>>(PA).Length, AR(PE).Length, AR(PA).Length,
              f({Id(3), Id(4)}), g({5, 6}), S(1, {Id(3), Id(4)}).s);
  std::printf("%u %u %u %u\n", x.Ids[0].v, x.Ids[1].v, y.Ids[1].v, z.Ids[0].v);
}
