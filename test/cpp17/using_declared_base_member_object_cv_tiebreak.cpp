// A base's member brought in by a using-declaration is ranked as if it were
// the derived class's ([over.match.funcs]/4): its implied object parameter
// is `cv D&`. pxx bound the object to `cv B&`, a derived-to-base step, and
// the cv tiebreak between `operator= (T)` and `operator= (T) volatile` never
// ran: std::atomic<int>'s `i = -1` (using __atomic_base<int>::operator=) was
// "ambiguous for operator=" (llvm Statistic.cpp, raw_socket_stream.cpp).
#include <atomic>
#include <stdio.h>
struct B {
  int v = 0;
  B () = default;
  constexpr B (int i) : v (i) {}
  int operator= (int i) noexcept { v = i; return i; }
  int operator= (int i) volatile noexcept { v = i + 100; return i; }
  int get () { return 1; }
  int get () const { return 2; }
  int f (int) { return 10; }
};
struct D : B {
  D () = default;
  constexpr D (int i) : B (i) {}
  using B::operator=;
  using B::get;
  using B::f;
  int f (long) { return 20; }
};
int main () {
  D d;
  d = 5;
  volatile D vd;
  vd = 6;
  const D cd;
  std::atomic<int> i {3};
  i = -1;
  std::atomic<long> l {3};
  l = 7L;
  std::atomic<unsigned> u {1};
  u = 9u;
  std::atomic<bool> b {true};
  b = false;
  printf ("%d %d %d %d %d %d %d %ld %u %d\n", d.v, (int) vd.v, d.get (), cd.get (), d.f (1), d.f (1L),
          i.load (), l.load (), u.load (), (int) b.load ());
}
