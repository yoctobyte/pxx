// A member class template's base names the enclosing class template's
// typedef: each enclosing instance's member template has its own base.
// pxx kept the pattern's (dependent) base in two ways: impl<int> written
// with concrete arguments inside the pattern was instantiated while the
// pattern was parsed, and std::map's _Rb_tree found an instance of
// _Rb_tree_impl in the enclosing instance's scope instead of the member
// template, so the second one asked for was the pattern's. Its
// _Node_allocator base stayed `rebind<...>::other`, and copying a
// std::map<Key, Value> inside Value found no _S_select_on_copy (jsoncpp's
// Value::dupPayload).
#include <cstdio>
#include <map>
#include <string>
#include <vector>
template<class T> struct al { int tag = sizeof (T); template<class U> struct rebind { typedef al<U> other; }; };
template<class V> struct tree {
  typedef typename al<V>::template rebind<V[2]>::other na;
  template<class C> struct impl : na { C c; };
  impl<int> m;
};
class Value {
public:
  class Key { public: Key (int i) : i_ (i) {} bool operator< (const Key &o) const { return i_ < o.i_; } int i_; };
  typedef std::map<Key, Value> Obj;
  Value () : n_ (0), m_ (nullptr) {}
  Value (int n) : n_ (n), m_ (nullptr) {}
  Value (const Value &o) : n_ (o.n_), m_ (o.m_ ? new Obj (*o.m_) : nullptr) {}
  Value &operator= (const Value &o) { if (this != &o) { delete m_; n_ = o.n_; m_ = o.m_ ? new Obj (*o.m_) : nullptr; } return *this; }
  ~Value () { delete m_; }
  Value &operator[] (int k) { if (!m_) m_ = new Obj; return (*m_)[Key (k)]; }
  int size () const { return m_ ? (int) m_->size () : 0; }
  int n_; Obj *m_;
};
int main () {
  tree<char> a; tree<double> b;
  Value v; v[1] = Value (5); v[2] = Value (7); v[2][3] = Value (9);
  Value w (v);
  std::vector<std::string *> vs;
  printf ("%d %d | %d %d %d %d\n", a.m.tag, b.m.tag, w.size (), w[1].n_, w[2].n_, w[2][3].n_);
}
