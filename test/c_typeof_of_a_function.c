/* typeof(f) where f is a function names f's function type (GNU typeof, C23).
   pxx read it as an object type: the glibc alias idiom made a data object,
   and typeof(f) *fp was refused. */
#include <stdio.h>
#include <string.h>
static int impl(int n, ...) { return n + 1; }
extern __typeof(impl) g __attribute__((alias("impl")));
int sq(int x) { return x * x; }
typeof(sq) sq2;
int sq2(int x) { return x * x * 2; }
static long twice(long v) { return v * 2; }
static const char *nm(void) { return "nm"; }
int counter = 7;
static int shadow(int a) { return a + 100; }
int main(void) {
  __typeof__(sq) *fp = sq;
  typeof(strlen) *sl = strlen;
  typeof(twice) *tw = twice;
  __typeof__(nm) *np = nm;
  typeof(counter) c2 = counter + 1;
  int r = ((typeof(twice) *)tw)(5);
  int shadow = 3;
  typeof(shadow) s2 = shadow * 2;
  printf("%d %d %d %d %d %s %d %d %d %d\n", g(41), sq2(3), fp(4), (int)sl("abcd"),
         (int)tw(21), np(), c2, r, s2, (int)sizeof(typeof(twice) *));
  return 0;
}
