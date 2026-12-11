// An empty class has no state. As an empty base (EBO) it shares its byte
// with the next member: unique_ptr's tuple<P*, default_delete> puts the
// deleter at offset 0, on the pointer. pxx assigned, copied and zeroed the
// empty class as a 1-byte struct, so `_M_deleter() = forward(u._M_deleter())`
// in unique_ptr's move assignment overwrote the low byte of the new pointer
// with the released one's (gcc cc1 crashed in update_printer). g++ prints
// "2 2 3 4 1".
#include <cstdio>
#include <memory>
struct pp {
  int a;
  pp (int x) : a (x) {}
  virtual ~pp () {}
  virtual int k () const { return a; }
};
struct E {};
struct H : E { long v; };
int main ()
{
  std::unique_ptr<pp> a = std::make_unique<pp> (1);
  a = std::make_unique<pp> (2);
  std::printf ("%d ", a->k ());
  std::unique_ptr<pp> b;
  b = std::move (a);
  std::printf ("%d ", b->k ());
  b = std::make_unique<pp> (3);
  std::printf ("%d ", b->k ());
  H h;
  h.v = 4;
  E &e = h;
  E other;
  e = other;
  e = E ();
  std::printf ("%ld ", h.v);
  std::printf ("%d\n", a == nullptr);
  return 0;
}
