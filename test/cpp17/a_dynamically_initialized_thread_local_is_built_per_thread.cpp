// A thread_local that needs dynamic initialization is built for every thread,
// on its first use there, and destroyed when that thread exits. It was built
// once, at startup, for the main thread only (a std::thread read a zeroed
// std::string), and a thread's destructors ran at exit. Object route, linked
// by g++. feature-cxx17-thread-local-dynamic-init-per-thread
#include <cstdio>
#include <string>
#include <pthread.h>
struct C { int v; C () : v (7) { std::printf ("C\n"); } ~C () { std::printf ("~C %d\n", v); } };
static thread_local std::string tname = "main";
thread_local C gc;
static int f () { static thread_local int n = std::printf ("%s", "") + 40; return ++n; }
static int g () { thread_local C lc; return ++lc.v; }
static void *run (void *) {
  std::printf ("t %zu %d %d %d %d\n", tname.size (), gc.v, f (), f (), g ());
  return nullptr;
}
int main () {
  std::printf ("m %zu %d %d %d\n", tname.size (), gc.v, f (), g ());
  tname = "x";
  pthread_t t; pthread_create (&t, nullptr, run, nullptr); pthread_join (t, nullptr);
  std::printf ("m %s %d %d\n", tname.c_str (), f (), g ());
  return 0;
}
