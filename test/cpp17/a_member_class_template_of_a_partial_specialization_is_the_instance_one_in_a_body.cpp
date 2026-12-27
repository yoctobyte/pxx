#include <cstdio>
#include <functional>
#include <type_traits>
#include <utility>
// a member class template of a class template, used in a member
// function template's body, callable with the outer template's argument
// types (googlemock's Action<F>::Init: fun_ = IgnoreArgs<decay_t<G>>{g},
// fun_ a std::function<F>)
template <class F> class Action;
template <class R, class... Args> class Action<R(Args...)> {
public:
  template <class G> void set(G &&g) { Init(std::forward<G>(g), std::false_type()); }
  R run(Args... a) { return fun_(a...); }
private:
  template <class G> void Init(G &&g, std::true_type) { fun_ = std::forward<G>(g); }
  template <class G> void Init(G &&g, std::false_type) {
    fun_ = IgnoreArgs<typename std::decay<G>::type>{std::forward<G>(g)};
  }
  template <class FunctionImpl> struct IgnoreArgs {
    template <class... InArgs> R operator()(const InArgs &...) const { return function_impl(); }
    FunctionImpl function_impl;
  };
  std::function<R(Args...)> fun_;
};
int main() {
  Action<int(int, long)> a;
  a.set([] { return 41; });
  std::printf("%d\n", a.run(1, 2) + 1);
}
