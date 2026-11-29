/* A cast to typeof(...) in a constant expression: LinuxKPI type_max(T) is
   __type_max(typeof(T)), and i915 static_asserts castable_to_type(n, pgoff_t).
   bug-c-a-cast-to-typeof-in-a-constant-expression-is-refused.
   Expected output is gcc's. */
#include <stdio.h>
typedef unsigned long pgoff_t;
#define is_signed_type(t)	((t)-1 < (t)1)
#define is_unsigned_type(t)	((t)-1 > (t)1)
#define	__is_constexpr(x) \
	__builtin_constant_p(x)

#define	__same_type(a, b)	__builtin_types_compatible_p(typeof(a), typeof(b))
#define __type_half_max(type) ((type)1 << (8*sizeof(type) - 1 - is_signed_type(type)))
#define __type_max(T) ((T)((__type_half_max(T) - 1) + __type_half_max(T)))
#define type_max(t)	__type_max(typeof(t))
#define type_max(t)	__type_max(typeof(t))
#define __type_min(T) ((T)((T)-type_max(T)-(T)1))
#define __type_min(T) ((T)((T)-type_max(T)-(T)1))
#define type_min(t)	__type_min(typeof(t))
#define type_min(t)	__type_min(typeof(t))
#define type_min(t)	__type_min(typeof(t))



#define __overflows_type_constexpr(x, T) (			\
	is_unsigned_type(typeof(x)) ?				\
		(x) > type_max(T) :				\
	is_unsigned_type(typeof(T)) ?				\
		(x) < 0 || (x) > type_max(T) :			\
	(x) < type_min(T) || (x) > type_max(T))

#define castable_to_type(n, T)						\
	__builtin_choose_expr(__is_constexpr(n),			\
			      !__overflows_type_constexpr(n, T),	\
			      __same_type(n, T))


enum { E1 = (typeof(pgoff_t))1, E2 = (typeof(unsigned char))300, E3 = (typeof(_Bool))5, E4 = (typeof(5))7,
       E5 = (typeof(typeof(pgoff_t)))2 };
_Static_assert(type_max(pgoff_t) == (pgoff_t)-1, "type_max");
int main(void) {
  pgoff_t n = 5; unsigned int m = 3;
  _Static_assert(castable_to_type(4, pgoff_t), "castable");
  printf("%d %d\n", castable_to_type(n, pgoff_t), castable_to_type(m, pgoff_t));
  printf("%d %d %d %d %d\n", E1, E2, E3, E4, E5);
  return 0;
}
