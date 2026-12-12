// Objects of static storage duration are destroyed at exit, in reverse order
// of construction: globals (a class, an aggregate holding one, an array) and
// block-scope statics, these only once constructed. pxx registered no
// destructor at all, so none of these lines printed.
#include <cstdio>
#include <map>
#include <string>
struct S {
  char c;
  S(char x) : c(x) { printf("ctor %c\n", c); }
  ~S() { printf("dtor %c\n", c); }
};
struct Agg { int n; S s; };
struct D { ~D() { printf("dtor D\n"); } };
struct E { int n = 0; E() { printf("ctor E\n"); } ~E() { printf("dtor E %d\n", n); } };
S a('a');
static Agg g{1, 'g'};
S arr[2] = {'x', 'y'};
D d;
E es[2];
static std::map<unsigned, std::string> m;  // default-constructed: destroyed once
std::string str = "a string long enough to live on the heap, not in place";
static S& local() { static S l('l'); return l; }
static S& never() { static S n('n'); return n; }
int main() {
  printf("main %c %zu\n", local().c, str.size());
  local();
  m[7] = "seven"; es[1].n = 5;
  printf("%zu %s\n", m.size(), m[7].c_str());
  if (a.c == 'z') never();
  return 0;
}
