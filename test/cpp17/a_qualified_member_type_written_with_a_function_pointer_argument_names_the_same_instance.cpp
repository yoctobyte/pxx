template <typename T> struct AR { int n; };
struct GV { int v; };
typedef GV (*ExFunc)(AR<GV>);
template <typename A, typename B> struct P { A a; B b; };
template <typename T> struct Al { };
template <typename T, typename A> struct Tree {
  struct It { It() {} explicit It(int *) {} };
  typedef It iterator;
  iterator find() { return iterator(nullptr); }
};
template <typename K, typename V, typename A = Al<P<const K, V>>> struct M {
  typedef Tree<P<const K, V>, A> Rep;
  Rep t;
  typedef typename Rep::iterator iterator;
  iterator find() { return t.find(); }
};
int main() { M<int, ExFunc> m; M<int, ExFunc>::iterator i = m.find(); (void)i; return 0; }
