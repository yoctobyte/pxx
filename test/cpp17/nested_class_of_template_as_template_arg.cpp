// A class nested in a class template, used as another template's argument
// inside the enclosing template: gcc's hash_map<K, V>::hash_entry as
// hash_table's Descriptor (`hash_table<hash_entry> m_table`). The nested
// class counted as non-dependent, so hash_table<pattern's hash_entry> was
// made while parsing, with `typedef Key compare_type` still Key:
// "no viable function for a call to find_with_hash".
#include <stdio.h>

template <typename D, bool Lazy = false> struct hash_table {
  typedef typename D::value_type value_type;
  typedef typename D::compare_type compare_type;
  value_type v;
  value_type &find_with_hash(const compare_type &, unsigned);
};
template <typename D, bool Lazy>
typename hash_table<D, Lazy>::value_type &
hash_table<D, Lazy>::find_with_hash(const compare_type &c, unsigned h) {
  v.k = c + (int)h;
  return v;
}

struct traits { typedef int key_type; static unsigned hash(const int &) { return 1; } };

template <typename K, typename V, typename Traits = traits> struct hash_map {
  typedef typename Traits::key_type Key;
  struct hash_entry { Key k; V m_value; typedef hash_entry value_type; typedef Key compare_type; };
  hash_table<hash_entry> m_table;
  V *get(const Key &k) {
    hash_entry &e = m_table.find_with_hash(k, Traits::hash(k));
    e.m_value = (V)(k * 10);
    return &e.m_value;
  }
};

int main() {
  hash_map<int, long> m;
  long *p = m.get(4);
  printf("%d %ld\n", m.m_table.v.k, *p);
  return 0;
}
