// A class only declared when an instantiation reaches it (resolving M's
// stack of unique_ptr<FB> prepares FB, whose Run names C &) was marked
// prepared with no members yet. Its members, declared later, were never
// resolved, and the C stage laid it out with int placeholders: cmake's
// class cmake came out 0x120 bytes instead of 0x8a8, and a member read
// through a pointer landed at the wrong offset.
#include <stdio.h>
#include <stddef.h>
#include <memory>
#include <stack>
#include <vector>
#include <utility>
class C;
class FB {
public:
  virtual ~FB () = default;
  bool Run (C &c);
private:
  int depth = 1;
};
class M {
public:
  C *c = nullptr;
  using P = std::unique_ptr<FB>;
  using T = std::stack<P, std::vector<P>>;
  T t;
  std::vector<T::size_type> v;
};
template <class T> struct Box { T v[3]; long n; };
class C {
public:
  int a;
  Box<double> box;
  std::vector<std::pair<int, double>> w;
  int b;
};
bool FB::Run (C &c) { return c.b > depth; }
// box and w are never named in this file (cmake's members were set by the
// constructor in another unit): only the layout places them
static int f (C *c) { return c->b * 10 + c->a; }
int main () {
  C *c = new C;
  c->a = 1;
  c->b = 7;
  M m;
  m.c = c;
  m.t.push (std::make_unique<FB> ());
  m.v.push_back (m.t.size ());
  printf ("size %zu b at %zu f %d run %d stack %zu\n", sizeof (C), offsetof (C, b), f (m.c),
          (int) m.t.top ()->Run (*c), m.v[0]);
  delete c;
  return 0;
}
