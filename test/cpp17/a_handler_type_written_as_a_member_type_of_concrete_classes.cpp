// A catch handler's type written as a member type of concrete classes
// outside any template (doctest's CHECK_THROWS_AS: `catch (const typename
// types::remove_const<typename types::remove_reference<E>::type>::type &)`)
// stayed a dependent name, and its type_info was "no type_info yet for this
// kind of thrown or caught type" (40 nlohmann unit tests).
#include <cstdio>
#include <stdexcept>
namespace t {
template <typename T> struct rc { using type = T; };
template <typename T> struct rc<const T> { using type = T; };
template <typename T> struct rr { using type = T; };
template <typename T> struct rr<T &> { using type = T; };
}
struct E { int v; };
int main () {
  int r = 0;
  try { throw E{3}; } catch (const typename t::rc<typename t::rr<E &>::type>::type &e) { r += e.v; } catch (...) { r += 100; }
  try { throw std::out_of_range ("x"); } catch (const typename t::rc<typename t::rr<std::logic_error>::type>::type &e) { r += 10; } catch (...) { r += 1000; }
  try { throw 7; } catch (typename t::rc<const int>::type i) { r += i * 100; }
  std::printf ("%d\n", r);
}
