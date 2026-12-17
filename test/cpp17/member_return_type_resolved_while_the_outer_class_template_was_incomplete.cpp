// iter<basic<>>::key () returns const typename object_t::key_type &, with
// object_t = typename B::object_t. rev<iterator>'s decltype asks for key ()
// while basic<> is mid-instantiation and has no object_t yet. The member
// type was retried later, but the reference type around it kept the
// unresolved answer, and binding key () to const std::string & went
// through basic_string's string_view constructor (nlohmann/json items ()).
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <iterator>
#include <utility>
template <class B> class iter {
 public:
  using iterator_category = std::bidirectional_iterator_tag; using value_type = int; using difference_type = long; using pointer = int *; using reference = int &;
 private:
  using object_t = typename B::object_t;
 public:
  typename object_t::iterator it;
  const typename object_t::key_type &key() const { return it->first; }
};
template <class Base> struct rev { using key_t = decltype(std::declval<Base>().key()); };
template <template <typename U, typename V, typename... Args> class ObjectType = std::map,
          class StringType = std::string, template <typename U> class AllocatorType = std::allocator>
class basic;
template <template <typename U, typename V, typename... Args> class ObjectType, class StringType,
          template <typename U> class AllocatorType>
class basic {
 public:
  using iterator = iter<basic>;
  using reverse_iterator = rev<iterator>;
  using object_t = ObjectType<StringType, basic, std::less<StringType>, AllocatorType<std::pair<const StringType, basic>>>;
  object_t *m = nullptr;
  int v = 0;
  iterator begin() { iterator r; r.it = m->begin(); return r; }
};
using J = basic<>;
int main() {
  J j; J::object_t o; j.m = &o; o["key"].v = 1;
  auto i = j.begin();
  const std::string &k = i.key();
  std::printf("%s %d\n", k.c_str(), (int)(&k == &o.begin()->first));
}
