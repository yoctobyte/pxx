// A qualified call of a base's member (base_t::erase (pos)) from a class that
// has `using base_t::erase;` and its own erase (iterator) ranks the base's
// overloads with the base's implied object. The using-declaration made
// erase (CIt) the derived class's member, erase (It) (hidden) stayed the
// base's, and the call was ambiguous (nlohmann's void_erase_map over
// std::map, the unit-custom-object-type test).
#include <cstdio>
struct It { int v; };
struct CIt { int v; CIt (It i) : v (i.v) {} };
template <class K> struct MT { int erase (CIt) { return 1; } int erase (It) { return 2; } int erase (const K &) { return 3; } };
template <class K> struct AU : MT<K> { using base_t = MT<K>; using base_t::erase; int erase (It p) { return 30 + base_t::erase (p); } };
template <class K> struct AV : MT<K> { using base_t = MT<K>; using iterator = It; using base_t::erase; void erase (iterator p) { base_t::erase (p); } };
int main () { AU<long> c; AV<long> d; d.erase (It {1}); std::printf ("%d %d\n", c.erase (It {1}), c.erase (5L)); }
