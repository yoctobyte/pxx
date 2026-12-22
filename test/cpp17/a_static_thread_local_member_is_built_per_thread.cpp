// A static thread_local data member that needs dynamic initialization is
// built per thread on first use, like a namespace-scope one. It was built once
// for the main thread: a thread saw size 0 and n 0. The wrapper's C spelling
// `int (*w (void))` also met a C bug (a parenthesized function declarator
// returned a function pointer; ++*w () was not an lvalue).
// feature-cxx17-thread-local-dynamic-init-per-thread
#include <cstdio>
#include <string>
#include <pthread.h>
struct K {
  static thread_local std::string s;
  static thread_local int n;
};
thread_local std::string K::s = "main";
thread_local int K::n = std::printf ("%s", "") + 5;
static void *run (void *) {
  std::printf ("t %zu %d\n", K::s.size (), ++K::n);
  return nullptr;
}
int main () {
  std::printf ("m %zu %d\n", K::s.size (), ++K::n);
  K::s = "x";
  pthread_t t; pthread_create (&t, nullptr, run, nullptr); pthread_join (t, nullptr);
  std::printf ("m %s %d\n", K::s.c_str (), K::n);
  return 0;
}
