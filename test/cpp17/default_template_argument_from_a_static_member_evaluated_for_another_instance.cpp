#include <cstdio>
template <typename T, unsigned N> struct Vec;
template <typename T> struct DefaultN {
  static constexpr unsigned Budget = 64;
  static constexpr unsigned Fit = Budget / sizeof(T);
  static constexpr unsigned value = Fit > 1 ? Fit : 1;
};
template <typename T, unsigned N> struct Storage { char elts[N * sizeof(T)]; };
template <typename T, unsigned N = DefaultN<T>::value> struct Vec : Storage<T, N> {
  unsigned size = 0;
  static constexpr unsigned inline_n = N;
};
struct Leaf { long a, b; };
template <typename X> struct Box { Vec<X> items; int tag; };
struct Mid { Vec<Leaf> leaves; int tag; };
struct Top { Vec<Mid> mids; int after; };
struct Deep { Vec<Box<Box<Leaf>>> boxes; int after; };
int main() {
  Top t; t.after = 9;
  Deep d; d.after = 7;
  std::printf("%u %u %u %zu %zu %zu %d\n", Vec<Leaf>::inline_n, Vec<Mid>::inline_n, Vec<Top>::inline_n,
              sizeof(Mid), sizeof(Top), sizeof(Vec<char>), t.after);
  std::printf("%u %u %zu %zu %d\n", Vec<Box<Leaf>>::inline_n, Vec<Box<Box<Leaf>>>::inline_n, sizeof(Box<Box<Leaf>>), sizeof(Deep), d.after);
}
