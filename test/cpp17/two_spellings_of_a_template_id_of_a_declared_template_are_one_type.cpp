// A template that is only declared is never instantiated, so its
// template-ids stay template-ids: two spellings with the same arguments
// must still be the same type (llvm Type.h's isSized passing its
// SmallPtrSetImpl<Type *> * to isSizedDerivedType, in a unit that does not
// include SmallPtrSet.h).
#include <cstdio>
template <class T> class SI;
struct Ty {
  int id = 5;
  bool sized(SI<Ty *> *v = nullptr) const { return derived(v); }
private:
  bool derived(SI<Ty *> *v) const;
};
bool Ty::derived(SI<Ty *> *v) const { return v == nullptr && id == 5; }
int main() { Ty t; std::printf("%d\n", (int)t.sized()); }
