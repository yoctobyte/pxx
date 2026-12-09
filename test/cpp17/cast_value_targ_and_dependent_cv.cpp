// A cast value template argument (gcc's UNKNOWN_LOCATION, ((location_t) 0), as
// int_hash's Empty) made the type count as dependent, and substituting a
// still-dependent typename dropped its cv: hash_map's hash_entry::equal
// (const hash_entry &, const Key &) took a non-const Key & (input.cc:
// "no viable function for a call to equal").
#include <stdio.h>
typedef unsigned long loc_t;
template <typename Type> struct ihb { typedef Type value_type; };
template <typename Type, Type E, Type D = E> struct ih : ihb<Type> {};
template <typename H, typename V> struct sht { typedef typename H::value_type key_type; static bool equal_keys(const key_type &a, const key_type &b) { return a == b; } };
template <typename K> struct dht : K {};
template <typename D> struct table { typedef typename D::value_type value_type; typedef typename D::compare_type compare_type; value_type e[4];
  value_type &find_with_hash(const compare_type &c, unsigned h);
  value_type &find(const compare_type &c) { return find_with_hash(c, 0); } };
template <typename D> typename table<D>::value_type &table<D>::find_with_hash(const compare_type &c, unsigned h) { for (int i = 0; i < 4; i++) if (D::equal(e[i], c)) return e[i]; return e[0]; }
template <typename KeyId, typename Value, typename Traits = sht<dht<KeyId>, Value>> class hmap {
 typedef typename Traits::key_type Key;
 struct hash_entry { Key m_key; Value m_value; typedef hash_entry value_type; typedef Key compare_type;
   static bool equal(const hash_entry &a, const Key &b) { return Traits::equal_keys(a.m_key, b); } };
 table<hash_entry> t;
public: int get(const Key &k) { return t.find(k).m_value; } void put(int i, Key k, Value v) { t.e[i].m_key = k; t.e[i].m_value = v; } };
typedef ih<loc_t, ((loc_t) 0), ((loc_t) 1)> lh;
int main() { hmap<lh, int> m; m.put(2, 7, 42); printf("%d\n", m.get(7)); }
