// A class template whose base is a template parameter, given another
// class template's instance: that instance was still a template-id when
// the outer instance's bases were substituted, the outer layout failed
// and every class deriving from it with it ("pxx cannot lay out class
// AAMemoryLocation", llvm OpenMPOpt.cpp and Attributor.h). The inner
// instance overrides a virtual with a covariant return, so laying it out
// takes its state class too.
#include <stdint.h>
struct Pos { int p; };
struct Node { int n; };
struct State { virtual bool valid() const = 0; };
template <typename T, T Best, T Worst>
struct IntState : State {
  T known = Worst, assumed = Best;
  bool valid() const override { return known == Worst; }
};
template <typename T = uint32_t, T Best = ~T(0), T Worst = 0>
struct BitState : IntState<T, Best, Worst> {};
template <typename S, typename B, class... Ts>
struct Wrapper : B, S {
  S &getState() override { return *this; }
  const S &getState() const override { return *this; }
};
enum Kind { None };
template <Kind K, typename B, typename Self>
struct Attr : B {};
struct Abstract : Pos, Node {
  virtual State &getState() = 0;
  virtual const State &getState() const = 0;
};
struct MemLoc : Attr<None, Wrapper<BitState<uint32_t, 511>, Abstract>, MemLoc> {};
static bool isValid(const MemLoc *m) { return m->getState().valid(); }
int main() {
  MemLoc m;
  int r = 0;
  if (!isValid(&m)) r |= 1;
  if (m.assumed != 511 || m.known != 0) r |= 2;
  m.known = 5;
  if (isValid(&m)) r |= 4;
  if (sizeof(MemLoc) != sizeof(Abstract) + sizeof(BitState<uint32_t, 511>)) r |= 8;
  return r;
}
