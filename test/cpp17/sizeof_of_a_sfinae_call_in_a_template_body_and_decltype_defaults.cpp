// googletest's printer dispatch (gtest-printers.h DefaultPrintTo):
// - sizeof(IsContainerTest<T>(0)) in a function template's body: the
//   operand's type was the one sema gave the pattern, so the overload
//   picked by SFINAE for the dependent T held for every T. It is now
//   recomputed under the instance's arguments;
// - a default template argument `class I = decltype(declval<const C &>()
//   .begin())`: substituted while the later parameters are still unset,
//   it was taken as dependent and never failed, so IsContainerTest<int>
//   kept the container overload.
#include <stdio.h>
#include <string>
#include <vector>
#include <type_traits>
#include <utility>
typedef int IsContainer;
template <class C, class Iterator = decltype (::std::declval<const C &> ().begin ()),
          class = decltype (::std::declval<const C &> ().end ()), class = decltype (++::std::declval<Iterator &> ()),
          class = decltype (*::std::declval<Iterator> ()), class = typename C::const_iterator>
IsContainer IsContainerTest (int) { return 0; }
typedef char IsNotContainer;
template <class C> IsNotContainer IsContainerTest (long) { return '\0'; }
template <typename C, bool = sizeof (IsContainerTest<C> (0)) == sizeof (IsContainer)> struct IRCI;
template <typename C> struct IRCI<C, false> : public std::false_type {};
template <typename C> struct IRCI<C, true> {
  using value_type = decltype (*std::declval<typename C::const_iterator> ());
  using type = std::is_same<typename std::remove_const<typename std::remove_reference<value_type>::type>::type, C>;
};
template <typename C> struct IRC : public IRCI<C>::type {};
enum K { kC, kP, kF, kO };
template <K k> struct W {};
int D (W<kC>) { return 1; } int D (W<kP>) { return 2; } int D (W<kF>) { return 3; } int D (W<kO>) { return 4; }
template <typename T> int pr (const T &) {
  return D (W < (sizeof (IsContainerTest<T> (0)) == sizeof (IsContainer)) && !IRC<T>::value
                  ? kC
                  : !std::is_pointer<T>::value ? kO
                  : std::is_function<typename std::remove_pointer<T>::type>::value ? kF : kP > ());
}
template <int N> struct Q { static const int v = N; };
template <typename T> int z () { return Q<sizeof (IsContainerTest<T> (0))>::v; }
template <class C, class I = decltype (std::declval<const C &> ().begin ())> int t (int) { return 1; }
template <class C> int t (long) { return 2; }
void fn () {}
int main ()
{
  int x = 1; std::vector<int> v; std::string s;
  printf ("%d %d %d %d %d | %d %d | %d %d\n", pr (x), pr (v), pr (s), pr (&x), pr (&fn),
          z<int> (), z<std::vector<int>> (), t<int> (0), t<std::vector<int>> (0));
  return 0;
}
