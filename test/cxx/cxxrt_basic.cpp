// The oracle for test/c_cxxrt_basic.c: the same scenarios in C++, built by
// g++. The C file lowers each one by hand the way the C++17 frontend lowers
// it onto lib/cxxrt; the two must print the same lines.
#include <cstdio>
#include <exception>
#include <new>
#include <stdexcept>
#include <string>

struct A { int v; };
struct B : A { };
struct Noisy {
  const char *n;
  ~Noisy() { std::printf("~%s uncaught=%d\n", n, std::uncaught_exceptions()); }
};

static void thrower(int k)
{
  Noisy a{"a"};
  Noisy b{"b"};
  if (k == 1) throw 42;
  if (k == 2) { B e; e.v = 7; throw e; }
  if (k == 3) throw "text";
}

int main()
{
  try { thrower(1); } catch (int i) { std::printf("1 caught int %d\n", i); }
  try { thrower(2); } catch (A &a) { std::printf("2 caught A v=%d\n", a.v); }
  try { thrower(3); } catch (int) { std::printf("3 wrong\n"); }
  catch (const char *s) { std::printf("3 caught const char* %s\n", s); }
  try {
    try { thrower(1); } catch (const char *) { std::printf("4 wrong\n"); }
  } catch (...) { std::printf("4 outer caught ...\n"); }
  try {
    try { thrower(2); } catch (B &) { std::printf("5 inner, rethrow\n"); throw; }
  } catch (A &a) { std::printf("5 outer caught A v=%d\n", a.v); }
  try {
    std::string s;
    s.at(5);
  } catch (std::exception &e) { std::printf("6 caught: %s\n", e.what()); }
  try {
    try { throw std::runtime_error("first"); }
    catch (std::exception &) { throw 99; }
  } catch (int i) { std::printf("7 caught replacement %d\n", i); }
  try {
    void *p = ::operator new(~(std::size_t)0 >> 2);
    std::printf("8 wrong %p\n", p);
  } catch (std::bad_alloc &e) { std::printf("8 caught: %s\n", e.what()); }
  std::printf("end uncaught=%d\n", std::uncaught_exceptions());
  return 0;
}
