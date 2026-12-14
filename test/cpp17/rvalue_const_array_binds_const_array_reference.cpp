// an array of const elements is a const type: an rvalue of it binds to a
// reference to const array, and std::begin's T (&)[N] takes
// std::declval<const R> () for R an array (cmake's cm::is_input_range,
// so cm::contains on a C array)
extern "C" int printf (const char *, ...);
template <typename T, unsigned long N> T *bg (T (&a)[N]) { return a; }
template <typename T> T &&dv ();
template <typename T, typename U> struct same { enum { v = 0 }; };
template <typename T> struct same<T, T> { enum { v = 1 }; };
template <typename R> int begins_const () { return same<decltype (bg (dv<const R> ())), const int *>::v; }
using CA = const int[3];
int f (const int (&a)[3]) { return a[1]; }
int f (int (&a)[3]) { return 100 + a[1]; }
int main () {
  CA x = {1, 2, 3};
  int y[3] = {4, 5, 6};
  printf ("%d %d %d %d\n", f (static_cast<CA &&> (x)), *bg (static_cast<CA &&> (x)), f (y), begins_const<int[3]> ());
  return 0;
}
