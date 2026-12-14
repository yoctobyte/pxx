// cmake's cmCoreTryCompile.cxx and the ArgumentParser types it uses:
//  - a call through a function reference or pointer takes exactly its
//    parameters, so std::function<R (A, B, C)> does not take a function
//    of two (std::is_invocable<F &, extra...> was true and the
//    cmArgumentParser Bind overloads were ambiguous)
//  - is_assignable sees a member operator= template (std::string's
//    operator= (const T &) for string_view, so optional<string> = sv)
//  - inherited constructors: the base's default arguments under the
//    instance's arguments (vector's allocator_type ()), an inherited
//    initializer_list constructor, no aggregate, and `using T::T;`
extern "C" int printf (const char *, ...);
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>
struct R { int k = 0; };
int g (R &r, std::string_view s) { r.k += (int) s.size (); return 1; }
struct P {
  int Bind (std::function<int (R &, std::string_view)> f) { R r; f (r, "abc"); return r.k; }
  int Bind (std::function<int (R &, std::string_view, std::string_view)>) { return -1; }
};
using F = int (R &, std::string_view);
template <typename Fn, typename = decltype (std::declval<Fn> () (1, 2))> int two (int) { return 1; }
template <typename Fn> int two (...) { return 0; }
template <typename T> struct Al { Al () {} int z = 9; };
template <typename T, typename A = Al<T>> struct Vb {
  using allocator_type = A;
  int n, z;
  Vb (int k, const allocator_type &a = allocator_type ()) : n (k), z (a.z) {}
};
struct Vd : Vb<int> { using Vb<int>::Vb; };
struct V : std::vector<int> { using std::vector<int>::vector; };
template <typename T> struct ME : public T { using T::T; };
template <typename T> struct NE;
template <typename T> struct NE<std::vector<T>> : public std::vector<T> { using std::vector<T>::vector; };
struct Args { ME<std::vector<std::string>> flags { 1, "CMAKE_FLAGS" }; NE<std::vector<std::string>> more { 2, "x" }; };
struct A { std::optional<std::string> s; };
int main () {
  P p;
  printf ("%d %d %d %d\n", p.Bind (g), (int) std::is_invocable<F &, R &, std::string_view, std::string_view>::value,
          two<int (&) (int)> (0), two<int (*) (int, int)> (0));
  std::optional<std::string> A::*m = &A::s;
  A a; std::string_view v ("hey"); a.*m = v;
  printf ("%s %d\n", a.s->c_str (), (int) std::is_assignable<std::string &, std::string_view &>::value);
  Vd d (2); V l { 4, 5 }; V w (3, 7); Args x; ME<std::vector<int>> e { 6, 7, 8 };
  printf ("%d %d %d %d %d %d %s %d %d\n", d.n, d.z, (int) l.size (), (int) w.size (), w[0], (int) x.flags.size (),
          x.flags[0].c_str (), (int) x.more.size (), (int) e.size ());
  printf ("%d %d %d\n", (int) std::is_aggregate<V>::value, (int) std::is_aggregate<ME<std::vector<int>>>::value,
          (int) std::is_aggregate<NE<std::vector<int>>>::value);
  return 0;
}
