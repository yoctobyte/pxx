// A static member of a class nested in a class template, named through a
// specialization that leaves a later parameter to its default
// (`R<int>::Cap::get (5)`). The qualifier arrives already in the
// instance's nested class; mapping it to the instance walked past the
// instance, found nothing, and fell back to the instance's own scope, so
// get was not declared there. llvm's ArrayRecycler<T, size_t Align =
// alignof (T)>::Capacity::get (reported by frank, from LLVM unit tests).
#include <cstddef>
#include <cstdio>
namespace nd {
template <class T, std::size_t Align = alignof (T)> class R {
public:
  class Cap {
    unsigned char I;
    explicit Cap (unsigned char i) : I (i) {}
  public:
    Cap () : I (0) {}
    static Cap get (std::size_t n) { return Cap (n ? 3 : 0); }
    std::size_t size () const { return std::size_t (1u) << I; }
  };
  static int g2 () { return (int) Align; }
};
template <class T, class U = int> struct S { struct In { static int get () { return sizeof (U); } }; };
struct O { int n; double d; };
typedef R<O> ARO;
int run () {
  ARO::Cap c = ARO::Cap::get (5);
  std::printf ("%d %d %d %d\n", (int) c.size (), (int) R<char>::Cap::get (0).size (), R<O>::g2 (), S<int>::In::get ());
  return 0;
}
}
int main () { return nd::run (); }
