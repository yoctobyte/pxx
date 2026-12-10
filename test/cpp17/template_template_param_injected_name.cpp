// A class template with a defaulted template template parameter
// (hash_table<D, Lazy, Allocator = xcallocator>): its injected name keyed the
// template template argument as a type, so `const hash_table &` named
// another instance than hash_table<D>; gcc hash-map.h:151 copy constructor.
#include <stdio.h>
enum mem_alloc_origin { HASH_TABLE_ORIGIN, HASH_MAP_ORIGIN };
template <typename T> struct xcallocator { };
template <typename D, bool Lazy = false, template <typename T> class Allocator = xcallocator>
class hash_table {
public:
  explicit hash_table (unsigned long n, bool ggc = false, bool s = true, bool g = false,
                       mem_alloc_origin o = HASH_TABLE_ORIGIN) : m_n (n) { }
  explicit hash_table (const hash_table &h, bool ggc = false, bool s = true, bool g = false,
                       mem_alloc_origin o = HASH_TABLE_ORIGIN) : m_n (h.m_n + 1) { }
  unsigned long m_n;
};
template <typename K, typename V>
class hash_map {
  struct hash_entry { K m_key; V m_value; };
public:
  explicit hash_map (unsigned long n = 13, bool ggc = false, bool s = true, bool g = false)
    : m_table (n, ggc, s, g, HASH_MAP_ORIGIN) { }
  explicit hash_map (const hash_map &h, bool ggc = false, bool s = true, bool g = false)
    : m_table (h.m_table, ggc, s, g, HASH_MAP_ORIGIN) { }
  hash_table<hash_entry> m_table;
};
int main () {
  hash_map<int, int> a (5);
  hash_map<int, int> *b = new hash_map<int, int> (a);
  printf ("%lu %lu\n", a.m_table.m_n, b->m_table.m_n);
}
