#include "shared_static_once.h"
int Counted::built;
int touch_a() { Holder::inl.v++; THolder<int>::tm.v += 10; return 0; }
