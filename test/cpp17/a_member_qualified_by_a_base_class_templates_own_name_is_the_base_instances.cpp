#include <cstdio>
template <class D, class R> struct VB { R Visit(int x) { return static_cast<D *>(this)->VisitInt(x); } };
template <class D, class R = void> struct CSV : VB<D, R> {};
template <class D, class R = void> struct CAV { R Visit(double d) { return static_cast<D *>(this)->VisitD(d); } };
struct EV : CSV<EV, void>, CAV<EV, void> {
  int n;
  EV(int k) : n(k) {}
  void VisitInt(int x) { std::printf("int %d %d\n", x, n); }
  void VisitD(double d) { std::printf("dbl %.1f %d\n", d, n); }
};
int main() {
  EV(1).CSV::Visit(5);
  EV(2).CAV::Visit(2.5);
  EV e(3); e.CSV::Visit(7);
}
