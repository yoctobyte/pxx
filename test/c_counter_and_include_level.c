/* gcc's __COUNTER__ and __INCLUDE_LEVEL__, in text, in #if and to #ifdef
   (and __LINE__/__FILE__ to defined()). NetBSD's __CTASSERT names its
   struct with them; left as text, two asserts on one line number of two
   headers collided (rump re-measure 2026-12-04). gcc is the oracle. */
#include <stdio.h>
#include "fixtures/include_level_outer.h"
#define CAT0(a, b) a ## b
#define CAT(a, b) CAT0(a, b)
struct CAT(s_, __COUNTER__) { int x; };
struct CAT(s_, __COUNTER__) { int y; };
#if __COUNTER__ == 3
static int if_counter_ok = 1;
#else
static int if_counter_ok = 0;
#endif
#if __INCLUDE_LEVEL__ == 0
static int if_level_ok = 1;
#else
static int if_level_ok = 0;
#endif
#ifdef __COUNTER__
static int d_counter = 1;
#else
static int d_counter = 0;
#endif
#if defined(__INCLUDE_LEVEL__) && defined(__LINE__) && defined(__FILE__)
static int d_level = 1;
#else
static int d_level = 0;
#endif
int main(void) {
  struct s_1 a = {1}; struct s_2 b = {2};
  printf("%d %d %d %d\n", inner_level, outer_level, __INCLUDE_LEVEL__, INNER_LEVEL);
  printf("%d %d %d %d %d %d\n", inner_counter, a.x, b.y, __COUNTER__, if_counter_ok, if_level_ok);
  printf("%d %d\n", d_counter, d_level);
  return 0;
}
