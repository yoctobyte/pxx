// A class declared, then a variable of the same name, then the class
// defined (gcc genautomata.cc `static struct description *description;`):
// the definition completes the declared class. A second class left the
// variable pointing at an incomplete one ("has no member units_num").
#include <stdio.h>
struct description;
static struct description *description;
struct description { int units_num; };
int f () { return description->units_num; }
int main () { struct description d = { 4 }; description = &d; printf ("%d\n", f ()); return 0; }
