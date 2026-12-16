#include <cstdio>
#include <type_traits>
template <int N, class T> struct Node {
  static int hits;
  using Next = Node<N - 1, T>;
  static int walk() { ++hits; return N + Next::walk(); }
};
template <class T> struct Node<0, T> { static int hits; static int walk() { ++hits; return 0; } };
template <int N, class T> int Node<N, T>::hits = 0;
template <class T> int Node<0, T>::hits = 0;
template <class T> using Alias = Node<700, T>;
struct A {}; struct B {}; struct C {};
int main() {
  int s = Node<700, A>::walk() + Alias<A>::walk() + Node<700, B>::walk() + Node<700, C>::walk();
  Alias<B>::walk();
  std::printf("%d %d %d %d %d %d\n", s, Node<700, A>::hits, Node<350, B>::hits, Node<0, C>::hits,
              (int)std::is_same<Alias<A>, Node<700, A>>::value, (int)std::is_same<Node<699, A>, Node<700, A>::Next>::value);
}
