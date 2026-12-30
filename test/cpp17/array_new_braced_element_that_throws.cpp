// new T[n]{a, b, ...}: an element whose initialization throws destroys the
// elements made before it, last first, and the array's memory is given back
// ([except.ctor]/3, [expr.new]/26). pxx did neither for a braced list: the
// array and every element before the throwing one leaked. Also the elements
// past the list (value-initialized) throwing, a list of scalars whose
// expression throws, and the paths that do not throw.
#include <cstdio>
#include <cstdlib>
#include <new>

static int arrays = 0;
void *operator new[](std::size_t n) { arrays++; return std::malloc(n); }
void operator delete[](void *p) noexcept { if (p) arrays--; std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { if (p) arrays--; std::free(p); }

static int live = 0, made = 0, fail_at = -1;
struct T {
  int v;
  T(int x = 100) : v(x) {
    if (made++ == fail_at) throw v;
    live++;
  }
  ~T() { std::printf("~T %d\n", v); live--; }
};

static int boom(int x) { if (x < 0) throw x; return x; }

int main(int argc, char **) {
  made = 0; fail_at = 2;
  try { new T[3]{1, 2, 3}; } catch (int e) { std::printf("caught %d\n", e); }
  std::printf("list: live %d arrays %d\n", live, arrays);

  int n = argc + 3;
  made = 0; fail_at = 3;
  try { new T[n]{4, 5}; } catch (int e) { std::printf("caught %d\n", e); }
  std::printf("list+rest: live %d arrays %d\n", live, arrays);

  try { new int[3]{1, boom(-7), 3}; } catch (int e) { std::printf("caught %d\n", e); }
  std::printf("scalars: arrays %d\n", arrays);

  made = 0; fail_at = -1;
  T *ok = new T[n]{7, 8};
  std::printf("ok: live %d %d %d %d\n", live, ok[0].v, ok[1].v, ok[3].v);
  delete[] ok;
  int *s = new int[3]{boom(1), 2, 3};
  std::printf("ints %d %d %d\n", s[0], s[1], s[2]);
  delete[] s;
  std::printf("end: live %d arrays %d\n", live, arrays);
  return 0;
}
