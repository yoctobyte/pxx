// llvm's Error.h: inside class ErrorList, derived from ErrorInfoBase with
// its own non-template isA, `E1.isA<ErrorList> ()` calls Error's member
// template. The name after `.` is looked up in the object's class; what the
// enclosing scope means by it does not matter ([basic.lookup.classref]).
// pxx asked the enclosing scope, found the inherited function, and parsed
// `E1.isA < ErrorList > ()`: "expected an expression" in ~55 LLVMSupport
// units. `.template` was refused the same way.
#include <stdio.h>
struct Info {
  virtual ~Info () {}
  virtual bool isA (const void *id) const { return id == &ID; }
  static char ID;
};
char Info::ID;
struct Err {
  Info *p;
  template <typename T> bool isA () const { return p && p->isA (&T::ID); }
  template <int N> int scaled (int x) const { return x * N; }
};
class List : public Info {
 public:
  static char ID;
  bool isA (const void *id) const override { return id == &ID || Info::isA (id); }
  static int join (Err E1, Err *E2) {
    int r = 0;
    if (E1.isA<List> ()) r += 1;
    if (E1.isA<Info> ()) r += 2;
    if (E2->template isA<Info> ()) r += 4;
    return r + E1.scaled<10> (3);
  }
  int scaled (int x) const { return x; }
  int use (Err e) const { return e.scaled<2> (scaled (5)); }
};
char List::ID;
int main () {
  Info i; List l;
  Err e {&i}, f {&l};
  printf ("%d %d %d\n", List::join (e, &f), List::join (f, &e), l.use (e));
}
