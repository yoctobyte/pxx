// A delete-expression and the deleting destructor (through a virtual
// destructor) call the class's own `operator delete`, a base's too
// ([expr.delete]/9). pxx always called the global one: gcc's pp_token,
// allocated in an obstack with a no-op class operator delete, was
// free()d, and the all-pxx cc1plus aborted "free(): invalid size" on
// its first diagnostic.
#include <cstdio>
#include <cstddef>
#include <new>
static char pool[256]; static size_t used; static int dels;
struct B { virtual ~B () = default; static void *operator new (size_t sz, int) { void *p = pool + used; used += (sz + 15) & ~15; return p; }
           static void operator delete (void *) { dels++; } int b = 1; };
struct D : B { ~D () override { std::printf ("~D %d\n", x); } int x = 7; };
struct L2 { static void *operator new (size_t sz, int) { void *p = pool + used; used += (sz + 15) & ~15; return p; }
            static void operator delete (void *) { dels += 10; } ~L2 () { delete first; } B *first = nullptr; };
int main () {
  B *p = new (0) D;
  delete p;
  L2 *l = new (0) L2;
  l->first = new (0) D;
  delete l;
  std::printf ("dels %d\n", dels);
  return 0;
}
