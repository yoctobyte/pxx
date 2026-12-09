// Names reached through the bases of a concrete template specialization,
// as gcc's own sources use them (mem-stats.h, dumpfile.h, vec.h).
#include <stdio.h>
#include <type_traits>

// a typedef two template bases up (mem-stats.h: nofree_ptr_hash<T>)
template <typename T> struct ptr_hash { typedef T *value_type; };
template <typename T> struct nofree : ptr_hash<T> {};
struct loc { int line; };

// a class nested in a class template, named through the instance
template <class T> struct desc {
  struct lh : nofree<loc> { static int hash(value_type l) { return l->line * 2; } };
  struct direct : ptr_hash<loc> { static int hash(value_type l) { return l->line + 1; } };
};
struct flat : nofree<loc> { static int hash(value_type l) { return l->line * 3; } };

// a member declared only in a base specialization (underlying_type) and
// casts to a member type of a concrete specialization (dumpfile.h)
enum dump_flag { DF_A = 1, DF_B = 4 };
typedef enum dump_flag dump_flags_t;
inline dump_flags_t operator|(dump_flags_t l, dump_flags_t r) {
  return (dump_flags_t)((std::underlying_type<dump_flags_t>::type)l |
                        (std::underlying_type<dump_flags_t>::type)r);
}
inline int sor(unsigned l, unsigned r) {
  return (std::make_signed<unsigned>::type)l | (std::make_signed<unsigned>::type)r;
}

// a class template declared without defaults, then defined with them (vec.h)
struct vl_ptr {};
struct vl_embed {};
struct va_heap { typedef vl_ptr default_layout; };
template <typename, typename, typename> struct vec;
template <typename T, typename A = va_heap, typename L = typename A::default_layout>
struct vec { int a = 2; };
template <typename T, typename A> struct vec<T, A, vl_ptr> { int p = 5; };
template <typename T> struct auto_vec : public vec<T> { int q = 9; };

int main() {
  loc x{21};
  printf("%d %d %d\n", desc<int>::lh::hash(&x), desc<char>::direct::hash(&x), flat::hash(&x));
  printf("%d %d\n", (int)(DF_A | DF_B), sor(8u, 3u));
  std::underlying_type<dump_flag>::type u = DF_B;
  printf("%d\n", (int)u);
  vec<int, va_heap, vl_embed> e;
  auto_vec<int> v;
  vec<long> w;
  printf("%d %d %d %d\n", e.a, v.p, v.q, w.p);
  return 0;
}
