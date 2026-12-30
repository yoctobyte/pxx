#include "shared_static_once.h"
int touch_a();
int main() {
  touch_a();
  std::printf("built=%d inl=%d tm=%d\n", Counted::built, Holder::inl.v, THolder<int>::tm.v);
  return 0;
}
