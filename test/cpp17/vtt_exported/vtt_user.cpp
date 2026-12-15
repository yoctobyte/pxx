#include "vtt.h"
#include <cstdio>
#include <memory>
int main()
{
  std::unique_ptr<D> d(new D);
  D x;
  M m;
  std::printf("%d %s %d %d\n", d->f(), d->s.c_str(), x.f(), m.f());
  return 0;
}
