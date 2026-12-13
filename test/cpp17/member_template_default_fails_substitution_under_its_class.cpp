// A member function template's default template argument naming the
// class's members, `typename = decltype (conv<T> (get ()))`, is
// substituted when the template is used, and a failure removes the
// candidate ([temp.deduct]/8). pxx deferred it for every member template:
// the probe never failed. libstdc++'s __is_invocable_impl::_S_test is one,
// so is_invocable_r took any conversion. Both a plain class and a class
// template's instance (whose get () returns its member alias).
#include <stdio.h>
struct X {
  static int *get ();
  template <typename T> static void conv (T);
  template <typename T, typename = decltype (conv<T> (get ()))> static char t (int);
  template <typename T> static double t (...);
};
template <typename R> struct Y {
  using Res = typename R::type;
  static Res get ();
  template <typename U> static void conv (U);
  template <typename U, typename = decltype (conv<U> (get ()))> static char t (int);
  template <typename U> static double t (...);
  using with_long = decltype (t<long> (1));
};
struct HasInt { using type = int; };
struct HasPtr { using type = int *; };
int main () {
  printf ("%d %d %d %d\n", (int) sizeof (X::t<long> (1)), (int) sizeof (X::t<int *> (1)),
          (int) sizeof (Y<HasInt>::with_long), (int) sizeof (Y<HasPtr>::with_long));
}
