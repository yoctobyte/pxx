// __has_trivial_destructor of a template-id (std::pair<edge, edge>) was
// false: it was not resolved to its instance. gcc vec::pop returns
// conditional<is_trivially_destructible<T>, T &, void>::type, so it became
// void and `edge_pair e = edges.pop ()` had no viable constructor.
#include <stdio.h>
#include <utility>
#include <type_traits>
struct E { int x; }; typedef E *edge;
template <class T> struct V { T a[4]; unsigned n = 0;
  using pop_ret_type = typename std::conditional<std::is_trivially_destructible<T>::value, T &, void>::type;
  pop_ret_type pop () { return static_cast<pop_ret_type> (a[--n]); } void push (const T &t) { a[n++] = t; } };
int main () {
  typedef std::pair<edge, edge> edge_pair;
  E e1{1}, e2{2}; V<edge_pair> v; v.push (edge_pair (&e1, &e2)); edge_pair e = v.pop ();
  printf ("%d %d %d %d\n", e.first->x, e.second->x, (int)std::is_trivially_destructible<std::pair<int, int> >::value, (int)__has_trivial_destructor (std::pair<int, int>));
}
