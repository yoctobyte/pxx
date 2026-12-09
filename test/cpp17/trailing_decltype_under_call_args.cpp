// A function template's trailing decltype return type is substituted
// under the call's arguments, with its parameters retyped accordingly,
// also when the call sits in another template's body being instantiated
// (vector reaching std::__niter_base(move_iterator)). A class's member
// alias decltype met from such a body is under the class's arguments
// (std::is_destructible's __is_destructible_impl).
#include <stdio.h>
#include <type_traits>

template <class I> struct MI { I c; I base() const { return c; } };
template <class I> MI<I> mk(I i) { return MI<I>{i}; }
template <class I> I nb(I i) { return i; }
template <class I> auto nb(MI<I> it) -> decltype(mk(nb(it.base()))) { return mk(nb(it.base())); }
template <class I> auto mem(MI<I> it) -> decltype(it.base()) { return it.base(); }
template <class I> auto wrap(I it) -> decltype(mk(it)) { return mk(it); }

template <class T> struct Use {
  int run(T *p) {
    MI<T *> m{p};
    return *nb(m).c + *mem(m) + std::is_destructible<T>::value;
  }
};

int main() {
  int a[3] = {1, 2, 3};
  MI<int *> m{a + 1};
  Use<int> u;
  printf("%d %d %d %d\n", *nb(m).c, *mem(m), *wrap(a).c, u.run(a + 2));
  return 0;
}
