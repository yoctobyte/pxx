// typeid: the type form and the expression form, static and dynamic
// (through the vptr for a polymorphic glvalue), compared with ==, and the
// &typeid(T) that std::function's manager stores. The objects are the
// Itanium ones the exception runtime uses, so they compare equal to
// libstdc++'s. Function types too: std::function's manager asks
// typeid(_Functor) of a plain function pointer.
#include <stdio.h>
#include <string.h>
#include <typeinfo>
struct Base { virtual ~Base() {} int b = 1; };
struct Derived : Base { int d = 2; };
struct Plain { int p; };
enum Color { RED, GREEN };
static int calls = 0;
static Plain make() { ++calls; return Plain{3}; }
static int twice(int x) { return 2 * x; }
int main() {
  Derived d;
  Base &br = d;
  Base *bp = &d;
  const std::type_info *ip = &typeid(int);
  printf("%d %d %d\n", typeid(br) == typeid(Derived), typeid(*bp) == typeid(Derived), typeid(bp) == typeid(Base *));
  printf("%d %d %d\n", *ip == typeid(int), typeid(int) == typeid(long), typeid(Color) == typeid(RED));
  printf("%d %d\n", typeid(make()) == typeid(Plain), calls);
  printf("%d %d\n", typeid(const int) == typeid(int), typeid(int &) == typeid(int));
  printf("%s %s %s\n", typeid(int).name(), typeid(Derived).name(), typeid(br).name());
  printf("%d\n", (int)strcmp(typeid(Plain *).name(), "P5Plain"));
  printf("%d\n", typeid(void) == typeid(void));
  printf("%s %s %d\n", typeid(twice).name(), typeid(&twice).name(), typeid(int (*)(int)) == typeid(&twice));
  return 0;
}
