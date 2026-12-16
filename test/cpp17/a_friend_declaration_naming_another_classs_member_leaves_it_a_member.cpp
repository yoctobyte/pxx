// `friend const L *R::get () const;` in L names R's member function: it
// grants L's access and leaves R::get a member. pxx marked the member
// itself a friend, and its out-of-line definition lost `this` and R's
// names: "`LT` was not declared" (llvm TableGen's RecTy::getListTy,
// befriended by ListRecTy; Record.cpp:143).
#include <cstdio>
class L;
class R {
  mutable const L *LT = nullptr;
  int k = 4;
public:
  const L *get () const;
  int kk () const { return k; }
};
class L : public R {
  friend const L *R::get () const;
  const R *E;
  explicit L (const R *t) : E (t) {}
public:
  const R *elem () const { return E; }
};
const L *R::get () const {
  if (!LT) LT = new L (this);
  return LT;
}
int main () { R r; std::printf ("%d %d\n", r.get () == r.get (), r.get ()->elem ()->kk ()); }
