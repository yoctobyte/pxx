#include <cstdio>
#include <cstddef>
struct ev { int wd; unsigned len; char name[]; };
struct pc { char c; int x[]; };
struct dl { double d; char t; short s[]; };
static_assert(sizeof(ev) == 8 && alignof(ev) == 4, "");
static_assert(sizeof(pc) == 4 && offsetof(pc, x) == 4, "");
static_assert(sizeof(dl) == 16 && offsetof(dl, s) == 10, "");
struct alignas(ev) G { char c[3]; };
struct W {
  void run() {
    struct Buffer { alignas(struct ev) char buffer[30 * (sizeof(struct ev) + 256)]; };
    Buffer b;
    std::printf("%zu %zu\n", sizeof(b), alignof(Buffer));
  }
};
int main() {
  W w; w.run();
  std::printf("%zu %zu %zu %zu %zu\n", sizeof(pc), offsetof(pc, x), sizeof(dl), offsetof(dl, s), alignof(G));
  dl *p = (dl *)new char[sizeof(dl) + 4 * sizeof(short)]();
  p->s[3] = 7; p->t = 2;
  std::printf("%d %d\n", p->s[3], p->t);
}
