// `void (M::*)(...)` inside a class template names the instance, as
// llvm IntervalMap's visitNodes (&IntervalMap::deleteNode) needs; so do a
// partial specialization's own name and a class nested in a template.
struct R { int v; };
template <typename T> struct M {
  template <typename N> void del(N *p) { (void)p; }
  void visit(void (M::*f)(R, unsigned));
  void del(R r, unsigned l);
  void clear();
  int hit = 0;
};
template <typename T> void M<T>::visit(void (M::*f)(R, unsigned)) { R r{3}; (this->*f)(r, 2); }
template <typename T> void M<T>::del(R r, unsigned l) { hit = r.v + (int)l; }
template <typename T> void M<T>::clear() { visit(&M::del); }

template <typename T> struct P;
template <typename T> struct P<T *> {
  void visit(void (P::*f)(int)) { (this->*f)(4); }
  void del(int l) { hit = l; }
  void clear() { visit(&P::del); }
  int hit = 0;
};
template <> struct P<int> {
  void visit(void (P::*f)(int)) { (this->*f)(6); }
  void del(int l) { hit = l; }
  void clear() { visit(&P::del); }
  int hit = 0;
};
template <typename T> struct O {
  struct I {
    void go(void (I::*f)()) { (this->*f)(); }
    void z() { hit = 9; }
    void run() { go(&I::z); }
    int hit = 0;
  };
};
int main() {
  M<int> m; m.clear();
  P<char *> a; a.clear();
  P<int> b; b.clear();
  O<int>::I c; c.run();
  return (m.hit == 5 && a.hit == 4 && b.hit == 6 && c.hit == 9) ? 0 : 1;
}
