// Parameter packs as libstdc++ uses them, each equal to g++:
// - a forwarding pack A&&... (make_unique, emplace_back): the pattern is
//   the whole declarator, (A&&)..., not A... under &&
// - a class template's pack in a non-template member function
//   (std::function's _M_invoke): H<int, int, long>::cnt(int, long), its
//   name mangled with the pack grouped, J...E
// - a member template of a class template instance named inside another
//   member template whose parameter has the same depth and index
//   (std::function's _M_not_empty_function)
extern "C" int printf(const char*, ...);

template<class... A> int count(A&&... a) { return (int)sizeof...(A); }
template<class... A> int sum(A&&... a) { int s = 0; int x[] = {0, (s += (int)a, 0)...}; (void)x; return s; }

struct S { int v; S(int a, int b) : v(a * 10 + b) { } };
template<class T, class... A> T make(A&&... a) { return T(a...); }

template<class R, class... A> struct H {
  static int cnt(A... a) { return (int)sizeof...(a) * 10 + (int)sizeof...(A); }
  static R call(R (*f)(A...), A... a) { return f(a...); }
};
int add(int a, long b) { return a + (int)b; }

template<class F> struct Q { template<class T> static int ne(const T&) { return 9; } };
template<class X> struct W { template<class F> int g(F f) { return Q<F>::ne(f); } };
template<class F> struct M { template<class T> static bool ne(const T&) { return true; } };
struct P { int x; };
template<class R> struct V { bool ok = false; template<class F> V(F&& f) { ok = M<F>::ne(f); } };

int main() {
  int k = 5;
  printf("%d %d %d\n", count(), count(1, k), count(k, 2.0, 'c'));
  printf("%d %d\n", sum(1, 2, 3), sum(k, k));
  S s = make<S>(4, k);
  printf("%d\n", s.v);
  printf("%d %d\n", H<int, int, long>::cnt(1, 2L), H<int, int, long>::call(add, 2, 3L));
  W<int> w;
  V<int> v = P{1};
  printf("%d %d\n", w.g(k), (int)v.ok);
  return 0;
}
