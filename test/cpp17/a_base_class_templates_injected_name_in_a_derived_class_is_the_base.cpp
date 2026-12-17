// In `class C1 : TO<C1, short>`, the base's injected class name TO, named
// without arguments, is the base TO<C1, short> ([temp.local]/1): as a
// qualifier (TO::k (), TO::FS<Ty...>) and as a type (using Base = TO;).
// It was the primary template: TO::k () called an undefined _ZN2TO1kEv,
// sizeof (Base) was 4, and TO::FS's sizeof (Base) was of an incomplete
// type (llvm's TrailingObjects, `using TO::FixedSizeStorage...`, frank).
#include <cstdio>
#include <cstddef>
template <class B, class T> struct TO {
  static int k () { return sizeof (B); }
  static constexpr size_t total (size_t c) { return sizeof (B) + c * 2; }
  template <class U> struct FS {
    static int z () { return sizeof (U) + sizeof (B); }
    template <size_t... N> struct with_counts {
      static constexpr size_t Size = total (N...);
      struct type { alignas (B) char buffer[Size]; };
    };
  };
};
struct C1 : TO<C1, short> {
  double d;
  using Base = TO;
  template <class U> using F = TO::FS<U>;
  static int a () { return TO::k (); }
};
template <class X> struct C2 : TO<C2<X>, X> {
  X v[3];
  static int a () { return C2::k (); }
};
int main () {
  std::printf ("%d %d %d %zu %d\n", C1::a (), C1::F<char>::z (), (int) sizeof (C1::Base),
               sizeof (C1::F<short>::with_counts<3>::type), C2<int>::a ());
}
