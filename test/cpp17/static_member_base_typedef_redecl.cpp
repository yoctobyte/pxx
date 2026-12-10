// SPDX-License-Identifier: Zlib
// A static member declared with a typedef from a template base (`const
// value_type &`, value_type = T * in pointer_hash<T>) and defined out of
// class with the type spelled out (`info *const &`) is the same function:
// pxx took the definition for a new non-static member with `this`, and
// callers' arguments landed one register off (gcc's genrecog,
// test_pattern_hasher). Compared with g++.
#include <cstdio>
#include <cstdint>
typedef unsigned hashval_t;
template <typename Type> struct typed_noop_remove { static inline void remove (Type &); };
template <typename Type> inline void typed_noop_remove <Type>::remove (Type &) {}
template <typename Type>
struct pointer_hash
{
  typedef Type *value_type;
  typedef Type *compare_type;
  static inline hashval_t hash (const value_type &);
  static inline bool equal (const value_type &existing, const compare_type &candidate);
  static const bool empty_zero_p = true;
};
template <typename Type> inline hashval_t pointer_hash <Type>::hash (const value_type &c) { return (hashval_t) ((intptr_t) c >> 3); }
template <typename Type> inline bool pointer_hash <Type>::equal (const value_type &e, const compare_type &c) { return e == c; }
template <typename T> struct nofree_ptr_hash : pointer_hash <T>, typed_noop_remove <T *> {};
struct info { int v; };
struct hasher : nofree_ptr_hash <info>
{
  static inline hashval_t hash (const value_type &);
  static inline bool equal (const value_type &, const compare_type &);
};
hashval_t
hasher::hash (info *const &a) { return a->v * 3; }
bool
hasher::equal (info *const &a, info *const &b) { return a->v == b->v; }
template <typename D> struct table {
  bool same (info *const &x, info *const &y) { return D::equal (x, y) && D::hash (x) == 9; }
};
int main ()
{
  info a{3}, b{3};
  table<hasher> t;
  std::printf ("%d\n", (int) t.same (&a, &b));
  return 0;
}
