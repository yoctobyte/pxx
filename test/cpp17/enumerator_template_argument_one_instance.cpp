// equal to g++: a template-id with enumerator arguments, instantiated while parsing (a
// member typedef) and again after sema, is one specialization. gcc tree-vect-stmts.cc's
// hash_set<int_hash<machine_mode, E_VOIDmode, E_BLKmode>> had two, and no viable iterator call.
#include <stdio.h>
enum machine_mode { E_VOIDmode, E_BLKmode, E_QImode };
template <typename T, T Empty, T Deleted = Empty> struct int_hash { typedef T value_type; static bool is_empty (T x) { return x == Empty; } };
template <typename Traits, bool Lazy = false> class hash_table {
public:
  typedef typename Traits::value_type value_type;
  class iterator { public: iterator () : m_slot (0) {} iterator (value_type *s) : m_slot (s) {} value_type *m_slot; bool operator != (const iterator &o) const { return m_slot != o.m_slot; } };
  iterator begin () const { return iterator (m_v); }
  iterator end () const { return iterator (); }
  value_type *m_v = 0;
};
template <typename KeyId, bool Lazy = false, typename Traits = KeyId> class hash_set {
public:
  class iterator { public: explicit iterator (const typename hash_table<Traits, Lazy>::iterator &it) : m_iter (it) {}
    bool operator != (const iterator &o) const { return m_iter != o.m_iter; }
  private: typename hash_table<Traits, Lazy>::iterator m_iter; };
  iterator begin () const { return iterator (m_table.begin ()); }
  iterator end () const { return iterator (m_table.end ()); }
private: hash_table<Traits, Lazy> m_table;
};
struct vec_info { typedef hash_set<int_hash<machine_mode, E_VOIDmode, E_BLKmode> > mode_set; mode_set used; };
int main () { vec_info v; int n = 0; for (vec_info::mode_set::iterator i = v.used.begin (); i != v.used.end (); ) { n++; break; } printf ("%d %d\n", n, (int) int_hash<machine_mode, E_VOIDmode, E_BLKmode>::is_empty (E_VOIDmode)); return 0; }
