// llvm YAMLTraits' trait probes: `test<Traits<T>> (nullptr)` against
// `test (SameType<Sig, &U::member> *)`. The explicit argument fixes U, so
// nothing is deduced from nullptr, and &U::member is a substitution
// failure when Traits<T> has no such member. pxx deduced from nullptr and
// always took test (...), so every probe was false and `io >> m` had no
// viable operator>>. Also: a probe's value first read while another
// template's body is instantiated is typed in the probe's own class (was
// typed in that body: `test` not declared, or the wrong overload).
#include <stdio.h>
#include <stddef.h>
#include <type_traits>
struct IO { int v = 0; };
template <class T, T> struct SameType;
template <class T> struct MappingTraits;
template <class T> struct has_MappingTraits {
  using Sig = void (*) (IO &, T &);
  template <typename U> static char test (SameType<Sig, &U::mapping> *);
  template <typename U> static double test (...);
  static bool const value = (sizeof (test<MappingTraits<T>> (nullptr)) == 1);
};
struct Meta { int x = 1; };
struct Other { int y; };
template <> struct MappingTraits<Meta> { static void mapping (IO &io, Meta &m) { io.v = m.x + 41; } };
template <typename T> inline std::enable_if_t<has_MappingTraits<T>::value, IO &> operator>> (IO &io, T &m) {
  MappingTraits<T>::mapping (io, m);
  return io;
}
template <class T> struct SequenceTraits;
template <class T> struct has_SequenceMethodTraits {
  using Signature_size = size_t (*) (class IO &, T &);
  template <typename U> static char test (SameType<Signature_size, &U::size> *);
  template <typename U> static double test (...);
  static bool const value = (sizeof (test<SequenceTraits<T>> (nullptr)) == 1);
};
struct V { int n = 3; };
template <> struct SequenceTraits<V> { static size_t size (IO &, V &v) { return v.n; } };
template <class T> struct has_SequenceTraits : std::integral_constant<bool, has_SequenceMethodTraits<T>::value> {};
struct Reader {
  template <class T> std::enable_if_t<has_SequenceTraits<T>::value, int> go (T &) { return 1; }
  template <class T> std::enable_if_t<!has_SequenceTraits<T>::value, int> go (T &) { return 2; }
  template <class T> int wrap (T &t) { return go (t) * 10 + (int) has_SequenceMethodTraits<T>::value; }
};
int main () {
  IO io; Meta m; V v; long l; Reader r;
  io >> m;
  printf ("%d %d %d\n", io.v, (int) has_MappingTraits<Meta>::value, (int) has_MappingTraits<Other>::value);
  printf ("%d %d\n", r.wrap (v), r.wrap (l));
}
