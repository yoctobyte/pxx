// A class whose member is an iterator into a std::list of itself (gcc's
// pair-fusion.cc: struct access_record { ...;
// std::list<access_record>::iterator place; }). Naming the iterator
// instantiates _List_node<access_record>, whose __aligned_membuf asks
// sizeof(access_record) while access_record is still being parsed:
// - the constant evaluator laid the incomplete class out for good (and
//   prepped its member types), so `place` was missing from the emitted
//   struct ("no member named 'place'");
// - before that, the storage bound `_M_storage[sizeof(_Tp)]` kept the
//   pattern's expression, evaluated later as 0 bytes: list nodes of size
//   0, and a division by zero at run time.
#include <stdio.h>
#include <list>

struct rec {
  long offset;
  std::list<int *> cand;
  std::list<rec>::iterator place;
  rec (long o) : offset (o) {}
};

int main ()
{
  std::list<rec> l;
  for (long i = 1; i <= 4; i++) {
    auto it = l.emplace (l.end (), i * 10);
    it->place = it;
  }
  long sum = 0;
  for (auto &r : l) sum += r.place->offset;
  printf ("%ld %d %d\n", sum, (int) l.size (),
          (int) (sizeof (rec) == sizeof (long) + sizeof (std::list<int *>) + sizeof (void *)));
  return 0;
}
