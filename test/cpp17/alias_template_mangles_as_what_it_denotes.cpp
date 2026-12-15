// an alias template's specialization mangles as the type it denotes
// (jsoncpp's `template <class T> using Allocator = typename
// std::conditional<false, SecureAllocator<T>, std::allocator<T>>::type`
// in Json::String): pxx wrote N2ma9AllocatorIcEE where g++ has SaIcE,
// and cmake's ctest found no JsonErrors functions over
// Json::Value::Members. The cx17_mangal block compares the _Z names of
// namespace ma with g++'s; this file also runs.
#include <cstdio>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>
namespace ma {
template <typename T> class SecAlloc : public std::allocator<T> {};
template <typename T>
using Allocator = typename std::conditional<false, SecAlloc<T>, std::allocator<T>>::type;
template <typename T> using Same = Allocator<T>;
using String = std::basic_string<char, std::char_traits<char>, Allocator<char>>;
struct V { using Members = std::vector<String>; };
enum Err { bad_object };
int count (Err, const V::Members &m);
int g (const V::Members &m) { return count (bad_object, m); }
int sizes (const std::vector<int, Same<int>> &v, const Allocator<char> *) { return (int) v.size (); }
}
int ma::count (Err e, const V::Members &m) { return (int) m.size () + (int) e; }
int main () {
  ma::V::Members m {"a", "b"};
  std::vector<int, ma::Same<int>> v {1, 2, 3};
  std::printf ("%d %d\n", ma::g (m), ma::sizes (v, nullptr));
}
