// std::vector<A> v{{1, k}}, A's only constructor `template <F> A (int, F &&)`:
// the nested list's element k was not analysed when the initializer_list
// constructor was weighed, F && deduced nothing from it, and no
// constructor of vector was viable (cmake's cmcmd.cxx: a vector of
// cmCommandLineArgument built from { "-t", One, setToValue (x) })
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>
struct A {
  template <typename F> A (int t, F &&f) : T (t), N (std::to_string (sizeof f)) {}
  int T; std::string N;
};
struct B {
  template <typename F> B (std::string n, int t, F &&f) : Name (std::move (n)), T (t), Call (std::forward<F> (f)) {}
  std::string Name; int T; std::function<int (int)> Call;
};
int main () {
  int k = 2;
  std::string s = "str";
  std::vector<A> a{ { 1, k }, { 2, s } };
  std::function<int (int)> twice = [] (int x) { return 2 * x; };
  std::vector<B> b{ { "-t", 1, twice }, { "-u", 2, [] (int x) { return x + 1; } } };
  std::printf ("%d %d %d %d\n", (int) a.size (), a[0].T, a[1].T, (int) (a[1].N == std::to_string (sizeof (std::string &))));
  std::printf ("%s %d %d %s %d\n", b[0].Name.c_str (), b[0].Call (5), b[0].T, b[1].Name.c_str (), b[1].Call (5));
}
