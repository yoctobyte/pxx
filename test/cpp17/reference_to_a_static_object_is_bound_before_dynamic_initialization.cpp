#include <cstdio>
#include <string>
struct Item { static const std::string DEFAULT; };
struct Entry { static std::string const &DEFAULT; };
extern int gi[4];
extern int &gr;
extern const std::string &nsref;
struct P { int a; std::string s; };
extern P gp;
extern int &gpa;
// dynamically initialized before the references below are defined: they
// must already be bound (constant initialization, [basic.start.static]/2)
namespace {
const std::string &LDEFAULT = Entry::DEFAULT;
int &lgr = gr;
const std::string *lns = &nsref;
int *lgpa = &gpa;
}
const std::string Item::DEFAULT = "DEFAULT";
std::string const &Entry::DEFAULT = Item::DEFAULT;
int gi[4] = { 1, 2, 3, 4 };
int &gr = gi[2];
const std::string &nsref = Item::DEFAULT;
P gp = { 9, "p" };
int &gpa = gp.a;
static int sv = 5;
static int &svr = sv;
int main() {
  std::printf("%s %d %s %d %d\n", LDEFAULT.c_str(), lgr, lns->c_str(), *lgpa, svr);
  return LDEFAULT == Item::DEFAULT ? 0 : 1;
}
