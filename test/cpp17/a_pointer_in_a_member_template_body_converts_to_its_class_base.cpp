#include <cstdio>
// a pointer to a class whose base is a template over its own base: in a
// member template's body, *p converts to that base (llvm Attributor.h
// updateAA (*AAPtr) with AAType : StateWrapper<BooleanState, AbstractAttribute>)
struct AbstractAttribute {
  int id = 0;
  virtual ~AbstractAttribute() = default;
  virtual int update() { return 1; }
};
struct BooleanState { bool known = false; };
template <class State, class BaseType> struct StateWrapper : public BaseType, public State {
  int stateKind() const { return 2; }
};
struct AAUndef : public StateWrapper<BooleanState, AbstractAttribute> {
  int update() override { return 7; }
};
struct Attributor {
  AbstractAttribute *table[4] = {};
  int updateAA(AbstractAttribute &AA) { return AA.update() + AA.id; }
  template <class AAType> AAType *lookupAAFor(int i) { return static_cast<AAType *>(table[i]); }
  template <class AAType> int getOrCreate(int i, bool force) {
    if (AAType *AAPtr = lookupAAFor<AAType>(i)) {
      if (force) return updateAA(*AAPtr);
      return AAPtr->stateKind();
    }
    return -1;
  }
};
int main() {
  Attributor A;
  AAUndef u;
  u.id = 30;
  A.table[1] = &u;
  std::printf("%d %d %d\n", A.getOrCreate<AAUndef>(1, true), A.getOrCreate<AAUndef>(1, false), A.getOrCreate<AAUndef>(0, true));
}
