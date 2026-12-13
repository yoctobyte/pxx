// googletest's ParameterizedTestSuiteInfo calls the INSTANTIATE generator
// through `ParamGenerator<T> (*)()`. ParamGenerator holds a shared_ptr, so
// it is returned through a hidden pointer as the function itself is
// emitted; the pointer type was lowered as a plain struct return and the
// call read a value the function never made (leveldb_tests crashed before
// its first test). A by-value class parameter goes by invisible reference
// through the pointer too.
#include <memory>
#include <string>
#include <vector>
#include <stdio.h>
struct G { std::shared_ptr<int> p; int k; };
static G Make () { return G {std::make_shared<int> (7), 3}; }
static int Take (G g, int d) { return *g.p + g.k + d; }
static std::string Name (std::string s) { return s + "!"; }
typedef G GenFn ();
struct Info { GenFn *fn; int (*take) (G, int); std::string nm; };
int main () {
  std::vector<Info> v;
  v.push_back (Info {&Make, &Take, "x"});
  for (auto &i : v) {
    G g ((*i.fn) ());
    G h = i.fn ();
    printf ("%d %d %d %ld %d\n", *g.p, g.k, *h.p, g.p.use_count (), i.take (h, 10));
  }
  GenFn *f = Make;
  GenFn &r = Make;
  G q (f ());
  std::string (*n) (std::string) = Name;
  printf ("%d %d %s\n", *q.p, r ().k, n ("hi").c_str ());
}
