// The g++ oracle for cxx_template.pas: each call deduces a specialization;
// the harness deduces the same ones and prints their symbols, which must be
// among the specializations g++ emits for this file (nm).
template <class T> void t1(T) {}
template <class T> void t2(const T &) {}
template <class T> void t3(T *) {}
template <class T> void t4(T &&) {}
template <class T, class U> void t5(T, U) {}
template <class... Ts> void t6(Ts...) {}
template <class T> struct W {};
template <class T> void t7(W<T>) {}
struct DW : W<long> {};
template <class T> void t8(const W<T> &) {}
template <class T> void t9(T, T) {}
template <class T = int> void t11(T * = nullptr) {}
template <class T> T t12(int) { return T(); }
template <class T> int po(T) { return 1; }
template <class T> int po(T *) { return 2; }
template <class T> int pw(T) { return 1; }
template <class T> int pw(W<T>) { return 2; }
template <class T> int pr(T &) { return 1; }
template <class T> int pr(const T &) { return 2; }
template <class T> int cq(const T *, int, const T &) { return 0; }
template <class T, int S = 10> T scaled(T v) { return v * S; }
template <class T, int N> struct Vec { static void id() {} };
auto mk(int k) { struct L { int v; int get() { return v; } }; return L{k}; }
template <class R, class C> int rd(R, R, C);
template <class Iter, class Cmp> int rd(Iter a, Iter b, Cmp c) { return 0; }
template <class T> W<T> &el(W<T> &w) { return w; }
int sh(W<char> &(*)(W<char> &)) { return 1; }
int sh(int) { return 0; }
template <class T> T twice(T x) { return x + x; }
template <class C, class T = int> struct Os {};
template <class C> struct Ob { int operator<<(int) { return 0; } };
auto gl = [](auto y) { return y * 2; };
template <class C> struct Om { template <class V> int put(V, C) { return 0; } };
template <class O, class T> int operator<<(O &&, const T &) { return 1; }
template <class C> struct Ox { struct sentry { static int id(C) { return 0; } }; int put(C c) { return sentry::id(c); } };
template <class C, class T> int ins(Os<C, T> &, const char *) { return 1; }
template <class T> int ins(Os<char, T> &, const char *) { return 2; }
template <class I> struct tr { typedef typename I::value_type value_type; };
template <class I> struct tr<I *> { typedef I value_type; };
template <class I, class C> struct It { typedef tr<I> tt; I p; };
struct Cn {};
template <class Lt, class Rt, class C> int ne(const It<Lt, C> &, const It<Rt, C> &) { return 1; }
template <class I, class C> int ne(const It<I, C> &, const It<I, C> &) { return 0; }
void calls() {
  int i = 0; const int ci = 0; int arr[3]; DW dw; W<char> wc;
  t1(1); t1(ci); t1(arr); t1("s");
  t2(ci); t2(arr);
  t3(&i); t3(&ci);
  t4(i); t4(1);
  t5(1, 'c');
  t6(1, 2.0, 'c'); t6();
  t7(wc); t8(dw);
  t9(1, 2);
  t11();
  t12<double>(1);
  po(&i); pw(wc); pr(ci);
  cq(arr, 3, 10); cq(&ci, 1, 2);
  scaled(4); scaled<int, 3>(4);
  Vec<int, 8>::id();
  rd(arr, arr + 2, 3);
  mk(1).get();
  W<char> &(*elp)(W<char> &) = el;
  elp(wc);
  sh(el);
  twice<short>(5);
  Os<char> os; ins(os, "x");
  Ob<char> ob; ob << 42;
  gl(3); gl(1.5);
  Om<char> om; om.put(5, 'c');
  Ox<char> ox; ox.put('a');
  It<int *, Cn> ia, ib;
  ne(ia, ib);
}
