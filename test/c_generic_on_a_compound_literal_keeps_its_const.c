/* _Generic on compound literals: `&(const T){..}` is a `const T *`, an array
   literal `(const int[]){..}` decays to `const int *`, `(int[]){..}` to
   `int *` (it matched nothing at all), and both survive systemd's
   const_generic `0 ? (ptr) : (void *)1`. `&cs` of a `const struct` too. A
   file-scope const literal is still writable storage for its init. */
#include <stdio.h>
struct pt { int x, y; };
#define K(...) _Generic((__VA_ARGS__), const struct pt *: "const pt*", struct pt *: "pt*", \
  const int *: "const int*", int *: "int*", const void *: "const void*", void *: "void*", \
  struct pt: "pt", int: "int", default: "other")
static const struct pt *gcp = &(const struct pt){7, 8};
static const int *garr = (const int[]){4, 5, 6};
int main(void) {
  const struct pt cs = {1, 2};
  struct pt ms = {3, 4};
  printf("%s %s\n", K(&(const struct pt){1, 2}), K(&(struct pt){1, 2}));
  printf("%s %s\n", K((const int[]){1, 2}), K((int[]){1, 2}));
  printf("%s %s\n", K(0 ? (&(const struct pt){1, 2}) : (void *)1), K(0 ? ((const int[]){3}) : (void *)1));
  printf("%s %s\n", K(0 ? (&(struct pt){1, 2}) : (void *)1), K(0 ? ((int[]){3}) : (void *)1));
  printf("%s %s %s %s\n", K(&cs), K(&ms), K(cs), K((struct pt){5, 6}));
  printf("%s %s\n", K((int){3}), K((const int){3}));
  printf("%d %d %d\n", gcp->y, garr[2], (&(const struct pt){9, 10})->x);
  return 0;
}
