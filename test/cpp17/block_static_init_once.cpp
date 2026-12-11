// SPDX-License-Identifier: Zlib
// A block-scope static with a constructor, or with an initializer that is
// not constant, is initialized once, on the first pass ([stmt.dcl]/4). pxx
// ran the initialization on every call: genmatch's function-local
// `static hash_map<location_hash, int> loc_id_map;` came back empty each
// time, and its line-number table took every location again. Compared with
// g++.
#include <cstdio>
#include <cstdlib>

static int made;
struct tab {
  int *m; int n;
  tab (unsigned size = 13) : m ((int *) calloc (size, sizeof (int))), n (0) { made++; }
};
template <typename K> struct mapt {
  tab t;
  explicit mapt (unsigned size = 13) : t (size) {}
};
struct pt { int x, y; };

static int seed () { static int calls; return ++calls * 10; }

static int f_default () { static tab t; return ++t.n; }
static int f_args () { static tab t (7); return ++t.n; }
static int f_tmpl () { static mapt<int> m; return ++m.t.n; }
static int f_scalar () { static int v = seed (); return ++v; }
static int f_list () { static pt p = { seed (), 2 }; return ++p.y; }

int main ()
{
  int a = 0, b = 0, c = 0, d = 0, e = 0;
  for (int i = 0; i < 3; i++)
    {
      a = f_default ();
      b = f_args ();
      c = f_tmpl ();
      d = f_scalar ();
      e = f_list ();
    }
  std::printf ("%d %d %d %d %d %d\n", a, b, c, d, e, made);
  return 0;
}
