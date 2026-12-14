// A condition that declares a reference tests the object it names:
// `if (T *&r = slot ())` is false when the slot holds a null pointer. pxx
// emits a reference as a C pointer and tested that, the slot's address,
// which is never null. gcc's deduction_guides_for (cp/pt.cc) then read a
// fresh, empty cache slot as filled, and the pxx-built cc1plus crashed on
// class template argument deduction. A reference to a class is converted
// to bool (cmake's `if (auto const &loc = this->BmiLocation)`, a
// cm::optional<std::string>).
#include <stdio.h>
#include <optional>
#include <string>
struct Pair { int purpose, value; };
static Pair *slots[2];
static Pair *&slot (int i) { return slots[i]; }
static int lookup (int i, int key) {
  Pair *cache = nullptr;
  if (Pair *&r = slot (i)) {
    cache = r;
    if (cache->purpose == key) return cache->value;
  } else {
    static Pair made[2];
    r = cache = &made[i];
    cache->purpose = key;
  }
  cache->value = key * 10 + i;
  return -cache->value;
}
struct Mod { std::optional<std::string> loc; };
static int loclen (const Mod &m) { if (auto const &l = m.loc) return (int) l->size (); return -1; }
static int n = 0;
static int &counter () { return n; }
int main () {
  int a = lookup (0, 4), b = lookup (0, 4), c = lookup (1, 7), d = lookup (1, 7);
  int zero = 3, steps = 0;
  if (int &z = zero) steps += z;
  zero = 0;
  if (int &z = zero) steps += 100; else steps += 1000 + z;
  while (int &k = counter ()) { if (k >= 3) break; k++; }
  counter () = 2;
  while (int &k = counter ()) { k--; steps++; }
  Mod m0, m1; m1.loc = "bmi.o";
  printf ("%d %d %d %d %d %d %d %d\n", a, b, c, d, steps, n, loclen (m0), loclen (m1));
}
