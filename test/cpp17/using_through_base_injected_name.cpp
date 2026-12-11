// The injected class name of a base without a user-declared constructor is
// found through the derived class: `using allocator::grow;` (gcc
// cp/module.cc, elf_out : data::allocator). g++ prints "2".
#include <stdio.h>
struct data { struct allocator { virtual char *grow (char *p, unsigned n) { return p + n; } virtual ~allocator () {} }; };
struct elf { };
struct elf_out : public data::allocator, public elf {
protected:
  using allocator::grow;
  char *grow (char *p, unsigned n) override { return p + 2 * n; }
public:
  char *g (char *p) { return grow (p, 1); }
};
int main () { char b[4]; elf_out e; printf ("%d\n", (int) (e.g (b) - b)); return 0; }
