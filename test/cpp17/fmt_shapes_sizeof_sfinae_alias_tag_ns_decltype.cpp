// fmt shapes, each once wrong in pxx:
// 1. sizeof (F::m) in a default template argument: a member F lacks is a
//    substitution failure (fmt's get_file picks the FILE overload by the
//    members it has); a member it has is fine.
// 2. `using Stat = struct stat;` names the existing struct (beside the
//    function stat), not a new local one.
// 3. decltype (...) in a namespace-scope alias, used from outside that
//    namespace, looks its names up where it was written.
#include <cstdio>
#include <sys/stat.h>
#include <type_traits>

struct A { int read_ptr; };
struct B : A { int p; };
template <typename F, typename std::enable_if<(sizeof (F::p) != 0), int>::type = 0> int g (F *, int) { return 1; }
template <typename F, typename std::enable_if<(sizeof (F::read_ptr) != 0), int>::type = 0> int g (F *, long) { return 2; }
int g (void *, ...) { return 3; }
template <typename F, typename std::enable_if<(sizeof (F::p) != 0), int>::type = 0> int k (F *) { return 1; }
int k (...) { return 3; }

namespace N {
  int f (int) { return 0; }
  long h (...) { return 0; }
  template <typename F, typename std::enable_if<(sizeof (F::p) != 0), int>::type = 0> short t (F *, int) { return 0; }
  long t (void *, ...) { return 0; }
  using T1 = decltype (f (1));
  using T2 = decltype (h (1));
  using T3 = decltype (t (static_cast<B *> (nullptr), 0));
  using T4 = decltype (t (static_cast<A *> (nullptr), 0));
}

int main () {
  A a; B b;
  printf ("%d %d %d %d\n", g (&a, 0), g (&b, 0), k (&a), k (&b));
  using Stat = struct stat;
  Stat st = Stat ();
  printf ("%d\n", (int) (fstat (0, &st) == 0 || fstat (0, &st) == -1));
  printf ("%d %d %d %d\n", (int) std::is_same<N::T1, int>::value, (int) std::is_same<N::T2, long>::value,
          (int) std::is_same<N::T3, short>::value, (int) std::is_same<N::T4, long>::value);
}
