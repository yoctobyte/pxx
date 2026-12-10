// equal to g++: GCC's __atomic_* and __sync_* builtins through std::atomic,
// atomic_flag and std::shared_ptr's use count; a function named __is_...
// (libstdc++'s __is_valid_cmpexch_failure_order) is called, not a trait
#include <atomic>
#include <memory>
#include <stdio.h>
int main () {
  std::atomic <int> a (5); a += 3; a.fetch_sub (1); int e = 7; bool ok = a.compare_exchange_strong (e, 10);
  std::atomic <long> b; b.store (40); long o = b.exchange (2);
  std::atomic_flag f = ATOMIC_FLAG_INIT; bool was = f.test_and_set (); f.clear ();
  int x = 1; int y = __atomic_load_n (&x, __ATOMIC_SEQ_CST); __atomic_store_n (&x, 9, __ATOMIC_RELEASE);
  int z = __sync_fetch_and_add (&x, 1);
  printf ("%d %d %ld %ld %d %d %d %d %d %d\n", a.load (), (int) ok, o, b.load (), (int) was, y, x, z,
    (int) __atomic_always_lock_free (sizeof (long), 0), (int) a.is_lock_free ());
  std::shared_ptr <int> q (new int (9)); std::shared_ptr <int> r = q;
  printf ("%d %ld\n", *r, q.use_count ());
  return 0;
}
