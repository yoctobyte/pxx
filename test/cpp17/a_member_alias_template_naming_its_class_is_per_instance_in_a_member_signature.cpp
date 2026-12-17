// A member alias template whose pattern names its enclosing class
// (`template <class C> using vbw = wr<bj, C>;`) is a member of the current
// instantiation, even with concrete arguments. In a member function's
// signature it was left as written, so every instance's g (vbw<char> *)
// meant the first instance's: bj<2>::h's call had no viable g (nlohmann's
// to_binary_vector lambda taking vector_binary_writer<std::uint8_t> & in a
// json::with_array_t<std::deque>, the unit-custom-array-type test).
#include <cstdio>
#include <vector>
template <class B, class C> struct wr { int n; static int k () { return B::kk; } };
template <int K> struct bj {
  static constexpr int kk = K;
  template <class C> using vbw = wr<bj, C>;
  static int f () { return vbw<char>::k (); }
  static int g (vbw<char> *w) { return K * 10 + w->n + vbw<char>::k (); }
  static int h () { vbw<char> w {3}; return g (&w); }
  template <class W> static int run (W write) { vbw<unsigned char> w {1}; return write (w); }
  static int lam () { return run ([] (vbw<unsigned char> &w) { return w.n + K * 100; }); }
  template <int K2> using other = bj<K2>;
};
int main () {
  std::printf ("%d %d %d %d\n", bj<1>::f (), bj<2>::f (), bj<1>::h (), bj<2>::h ());
  std::printf ("%d %d %d\n", bj<1>::lam (), bj<2>::lam (), bj<1>::other<3>::h ());
}
