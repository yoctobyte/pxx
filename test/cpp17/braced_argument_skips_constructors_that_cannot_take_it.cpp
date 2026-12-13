// A braced argument to an overloaded function: a class whose constructors
// cannot take the list is not a candidate conversion. pxx counted the list
// as fitting whenever the class had an initializer_list constructor or a
// constructor template, without checking either: llvm's
// xxHash64({(const char *) p, n}) was ambiguous between StringRef and
// ArrayRef<uint8_t> (xxhash.cpp). An initializer_list<E> constructor takes
// the list only when every element converts to E; a constructor template
// only when it takes that many arguments.
#include <initializer_list>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <type_traits>
struct SR { SR (const char *, size_t) {} };
template <typename T> struct ARL {
  ARL (const T *, size_t) {}
  ARL (std::initializer_list<T>) {}
};
template <typename T> struct ART {
  ART (const T *, size_t) {}
  template <typename C, typename = std::enable_if_t<std::is_integral<decltype (C ().size ())>::value>>
  ART (const C &) {}
};
template <typename T> struct ARP {
  template <typename... A> ARP (A...) {}
};
static int h1 (SR) { return 1; }
static int h1 (ARL<uint8_t>) { return 2; }
static int h2 (SR) { return 1; }
static int h2 (ART<uint8_t>) { return 2; }
static int h3 (ARL<int>) { return 3; }
static int h3 (SR) { return 4; }
static int h4 (ARP<int>) { return 5; }
int main () {
  const char *p = "ab";
  size_t n = 2;
  printf ("%d %d %d %d %d\n", h1 ({p, n}), h2 ({p, n}), h3 ({1, 2, 3}), h4 ({1, 2, 3}), h1 ({p, 2}));
}
