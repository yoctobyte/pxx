// std::size_t declared as doctest declares it, a typedef of
// decltype (sizeof (void *)), before the standard headers. A template value
// parameter of that type kept the decltype as its type, so `N - 1` had
// invalid operands (nlohmann json's put_literal), and an index_sequence
// <Is...> = integer_sequence<size_t, Is...> parameter did not match the
// instance's integer_sequence<unsigned long, ...> (json's
// make_ascii_copyable had no viable function). std::atomic<std::size_t> must
// be atomic<unsigned long>, with its operator ++.
namespace std { typedef decltype(sizeof(void *)) size_t; }
#include <atomic>
#include <cstddef>
#include <cstdio>

template <class T, T... I> struct iseq { static constexpr std::size_t size() { return sizeof...(I); } };
template <std::size_t... I> using idx = iseq<std::size_t, I...>;
template <std::size_t... I> constexpr std::size_t sum(idx<I...>) { return (I + ... + 0); }

template <class B> struct Ser {
  template <std::size_t N> void put(const char (&s)[N]) {
    constexpr std::size_t length = N - 1;
    static_assert(length < 64, "fits");
    n += length;
    (void)s;
  }
  std::size_t n = 0;
  void go() { put("true"); put("[]"); }
};
template <std::size_t K> constexpr std::size_t twice() { return K * 2; }

template <class T> struct Lanes {
  T lanes[4] = {};
  T &mine() {
    static std::atomic<std::size_t> counter;
    std::size_t i = counter++ % 4;
    return lanes[i];
  }
};

int main() {
  Ser<int> s;
  s.go();
  Lanes<int> l;
  for (int i = 0; i < 6; i++) l.mine() += i;
  std::printf("%zu %zu %zu\n", s.n, twice<21>(), sum(idx<1, 2, 3>{}));
  std::printf("%d %d %d %d\n", l.lanes[0], l.lanes[1], l.lanes[2], l.lanes[3]);
  return 0;
}
