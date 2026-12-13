// Layouts that must equal g++'s, or a pxx object cannot share these
// types with a g++ one (ninja's BuildLog between pxx's build_log.o and
// g++'s test objects):
//  - [[no_unique_address]] of an empty class overlaps like an empty base,
//    and a class whose only member is one is empty: libstdc++ 15's
//    _Hashtable_ebo_helper, so std::unordered_map is 56 bytes;
//  - __is_empty of a specialization not instantiated yet
//    (std::equal_to<int>) is the class's own answer;
//  - an enumerator of a class template's pattern is not remembered under
//    the first instance's arguments: std::string after <unordered_map>
//    (basic_string<wchar_t>'s _S_local_capacity) is 32 bytes.
// And two friend shapes: one only declared in its class and defined at
// namespace scope is this file's external definition (googletest's
// MakeAndRegisterTestInfo, missing from gtest-all.o); one defined in its
// class is inline, local to each object.
#include <string>
#include <unordered_map>
#include <functional>
#include <stdio.h>
#include <stddef.h>
struct E { E () {} E (const E &) {} E &operator= (const E &) { return *this; } };
struct E2 {};
template <class T, bool = __is_empty (T)> struct EH { [[__no_unique_address__]] T o; };
template <class T> struct EH<T, false> { T o; };
struct A { [[__no_unique_address__]] EH<E> h {}; long x = 7; };
struct B : A { [[__no_unique_address__]] EH<E2> e {}; };
struct C : B { [[__no_unique_address__]] EH<E> a {}; long y = 9; };
struct D { [[no_unique_address]] E e; long x; };
template <class Ch> struct BS {
  enum { cap = 15 / sizeof (Ch) };
  union { Ch buf[cap + 1]; long ac; };
  long len;
};
template <class T> struct Hs;
template <> struct Hs<BS<int>> { size_t operator() (const BS<int> &s) const { return sizeof (s.buf); } };
static int probe () { BS<int> w; return (int) Hs<BS<int>> () (w); }
static EH<E2> mk () { return EH<E2> (); }
namespace fr { struct T; T *make (int); }
namespace fr { struct T { friend T *fr::make (int); int v; friend int peek (const T &t) { return t.v; } }; }
namespace fr { T *make (int x) { static T t; t.v = x; return &t; } }
template <class T> struct TB {};
template <class T> struct TD : TB<T> { bool operator() (T a) const { return a; } };
int main () {
  A a; a.x = 0x1122334455667788; A b = a; A c; c = b; D d {E (), 5}; D d2 = d; C cc;
  printf ("%zu %zu %zu %zu %zu | %lx %lx %ld %ld %ld\n", sizeof (EH<E>), sizeof (A), sizeof (B), sizeof (C), sizeof (D),
          b.x, c.x, d2.x, cc.x, cc.y);
  B b1, b2; b2.x = 0x55; b1.x = 0x1234; b1.e = b2.e; b1.e = mk (); b1.e.o = E2 (); B b3 (b2); b3 = b1;
  printf ("%lx %lx %zu %d\n", b1.x, b3.x, offsetof (B, e), peek (*fr::make (6)));
  printf ("%d %d %d %d %d %d\n", (int) __is_empty (EH<E>), (int) __is_empty (A), (int) __is_empty (std::equal_to<int>),
          (int) __is_empty (std::hash<int>), (int) __is_empty (TD<int>), (int) __is_empty (EH<int>));
  std::unordered_map<std::string, int> m; m["a"] = 1; m["bb"] = 2;
  for (int i = 0; i < 100; i++) m[std::to_string (i)] = i;
  std::string s ("abcdefghijklmnopq");
  printf ("%zu %zu %zu %d %d | %zu %zu %d | %zu %s\n", sizeof (m), sizeof (std::unordered_map<int, int>), m.size (), m["bb"], m["57"],
          sizeof (BS<char>), sizeof (BS<int>), probe (), sizeof (std::string), s.c_str ());
}
