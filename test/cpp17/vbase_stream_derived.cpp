// A class deriving from std::ostringstream: its C1 passes a sub-VTT of its
// own VTT to libstdc++'s basic_ostringstream base-object constructor (C2),
// and its vtables point into construction vtables for the library bases.
#include <iostream>
#include <sstream>
#include <string>
struct tagged : std::ostringstream {
  int id;
  tagged (int i) : id (i) {}
  ~tagged () { std::cout << "~tagged " << id << std::endl; }
};
int main () {
  {
    tagged t (3);
    std::ostream &os = t;
    os << "hello " << 1.5 << ' ' << 42;
    std::cout << t.str () << " " << t.id << std::endl;
  }
  tagged *p = new tagged (9);
  std::ostream *op = p;
  *op << "heap";
  std::cout << p->str () << std::endl;
  delete op;
  std::cout << "done" << std::endl;
  return 0;
}
