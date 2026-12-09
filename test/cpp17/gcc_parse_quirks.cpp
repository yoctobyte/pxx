// Parser quirks from gcc 15.2's own sources (pxx2's census).
#include <stddef.h>
#include <stdio.h>
#include <type_traits>

// a statement that starts with a ::-qualified type (text-art/types.h)
static size_t get_idx(int c) { return (size_t)c * 2; }
namespace ns { typedef int counter; }

// an elaborated class in a later parameter declares it for what follows
// (tree-ssa-loop-manip.h, lto-streamer.h)
extern bool f(int u, class T1 *n);
extern void g(T1 *);
struct T1 { int v; };
bool f(int u, T1 *n) { return n->v == u; }
void g(T1 *p) { p->v += 1; }

// a class first named in a member function pointer's parameters (langhooks.h)
struct hooks { int (*get_info)(int, struct fixed_point_info *); };
struct fixed_point_info { int v; };
static int gi(int a, fixed_point_info *p) { return a + p->v; }

// an enum and a variable of the same name (machmode.h GET_MODE_CLASS)
enum mode_class { MC_A, MC_B, MC_C };
extern const unsigned char mode_class[3];
const unsigned char mode_class[3] = {2, 0, 1};
struct sstat { int a; };
static int sstat(int x) { return x + 100; }

// decltype(e):: as a nested-name-specifier in expressions and declarations
std::true_type ft(int);
struct DS { static const int v = 5; typedef long T; };
DS dg();

int main() {
  ::size_t idx = get_idx(21);
  ::ns::counter k = 3;
  T1 t{41};
  g(&t);
  int *p = __null;
  long z = __null;
  printf("%d %d %d %d %ld\n", (int)idx, k, (int)f(42, &t), p == NULL, z);
  hooks h;
  h.get_info = gi;
  fixed_point_info fp{4};
  int m = 0;
  enum mode_class c = (enum mode_class) mode_class[m];
  int sz = (int)sizeof(enum mode_class);
  struct sstat st;
  st.a = sstat(1);
  printf("%d %d %d %d %d\n", h.get_info(3, &fp), (int)c, (int)mode_class[2], sz, st.a);
  int da = decltype(ft(0))::value;
  int db = decltype(dg())::v + 1;
  decltype(dg())::T dc = 7;
  printf("%d %d %ld %d\n", da, db, dc, (int)sizeof(decltype(dg())::T));
  return 0;
}
