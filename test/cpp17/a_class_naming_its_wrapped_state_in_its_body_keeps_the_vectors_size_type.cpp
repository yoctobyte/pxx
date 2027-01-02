// A class naming, in its body, the state it derives from through a wrapper
// (llvm Attributor.h: AAPotentialValues : StateWrapper<PotentialLLVMValuesState,
// AbstractAttribute> { using Base = StateWrapper<...>; }). Keying the base for
// a lookup instantiated the state in the middle of std::pair's members,
// sizeof of the pair failed in that cycle, and the vector's size type
// (a conditional_t on sizeof) stayed unfolded: set_size had no viable
// function. Oracle: g++.
#include <cstdint>
#include <cstdio>
#include <type_traits>
#include <new>
#include <utility>

template <class Size_T> struct VBase {
  Size_T Sz = 0;
  void set_size(std::size_t N) { Sz = Size_T(N); }
};
template <class T>
using SizeType = std::conditional_t<sizeof(T) < 4 && sizeof(void *) >= 8, std::uint64_t, std::uint32_t>;
template <class T> struct Vec : VBase<SizeType<T>> {
  alignas(T) unsigned char Raw[4 * sizeof(T)];
  T *data() { return reinterpret_cast<T *>(Raw); }
  const T *data() const { return reinterpret_cast<const T *>(Raw); }
  Vec() {}
  Vec(const Vec &O) { *this = O; }
  Vec &operator=(const Vec &O) {
    for (std::size_t I = 0; I < O.Sz; ++I) new (data() + I) T(O.data()[I]);
    this->set_size(O.Sz);
    return *this;
  }
  void push(const T &V) { new (data() + this->Sz) T(V); this->set_size(this->Sz + 1); }
};

struct Value { int v; };
struct Ctx : std::pair<Value *, const Value *> {
  using Base = std::pair<Value *, const Value *>;
  Ctx(const Base &B) : Base(B) {}
};
enum Scope : std::uint8_t { Intra = 1 };

struct Node {};
struct State {};
template <class StateTy, class BaseType, class... Ts> struct Wrapper : BaseType, StateTy {};
struct Attr : Node {};
template <class M> struct Values : State { Vec<M> Set; };
using CtxValues = Values<std::pair<Ctx, Scope>>;
struct PotentialValues : Wrapper<CtxValues, Attr> {
  using Base = Wrapper<CtxValues, Attr>;
};

int main() {
  Value x{7}, y{9};
  CtxValues a, b;
  b.Set.push(std::pair<Ctx, Scope>(Ctx(Ctx::Base(&x, &y)), Intra));
  b.Set.push(std::pair<Ctx, Scope>(Ctx(Ctx::Base(&y, &x)), Intra));
  a = b;
  std::printf("%d %d %d %d\n", int(a.Set.Sz), a.Set.data()[0].first.first->v, a.Set.data()[1].first.first->v,
              int(sizeof(SizeType<std::pair<Ctx, Scope>>)));
  PotentialValues p;
  std::printf("%d\n", int(p.Set.Sz));
  return 0;
}
