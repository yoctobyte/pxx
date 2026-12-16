// An alias template's specialization as a qualifier names the class it
// stands for, bases included: `ilist<Node>::iterator E` (llvm ilist<T> =
// iplist<T>, iterator from iplist_impl) was parsed as a value.
#include <cstdio>
namespace ns {
template <class T, class... O> struct Impl { typedef T iterator; static const int tag = 4; };
template <class T, class... O> struct P : Impl<T, O...> { };
template <class T, class... O> using A = P<T, O...>;
template <class T> using B = P<T, char>;
}
int main()
{
  ns::A<int> x;
  (void)x;
  ns::A<int>::iterator a = 3;
  ns::A<long>::iterator b = 4;
  ns::B<short>::iterator c = 5;
  int t = ns::A<int>::tag;
  std::printf("%d %ld %d %d %zu\n", a, b, (int)c, t, sizeof(ns::B<short>::iterator));
  return 0;
}
