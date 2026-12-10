// `if (T x = e)` / `while (T x = e)` with T a class: the condition is x
// contextually converted to bool (explicit operator bool). The variable
// itself was tested, a struct in a C condition (gcc
// diagnostic-format-json.cc: if (std::unique_ptr<json::object> loc_obj = ...)).
#include <stdio.h>
#include <memory>
struct Obj { int v = 3; };
struct B { int k; explicit operator bool () const { return k > 1; } };
static std::unique_ptr<Obj> mk (int k) { if (k) return std::make_unique<Obj> (); return nullptr; }
int main () {
  int n = 0;
  for (int i = 0; i < 3; i++)
    if (std::unique_ptr<Obj> o = mk (i))
      n += o->v;
  for (int i = 0; i < 4; i++)
    if (B b = B{i})
      n += 10 * b.k;
  int j = 0;
  while (B c = B{3 - j})
    { n += 100; j++; }
  printf ("%d\n", n);
  return 0;
}
