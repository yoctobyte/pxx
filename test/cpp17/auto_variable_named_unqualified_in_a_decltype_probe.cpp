// An `auto` variable at namespace scope is deduced on use, so naming it
// unqualified inside a decltype that is being tried for SFINAE deduces it.
// Only a local `auto` waits for its body. It was taken for one, left
// undeduced, and the probe always failed: `make (21)` found no viable
// function and is_detected was false (a qualified name worked).
#include <stdio.h>
#include "auto_variable_named_unqualified_in_a_decltype_probe.h"
int main () {
  printf ("%d\n", make (21).v);
  printf ("%d %d\n", (int) has_to<serializer<int>, box, int>::value,
          (int) is_detected<to_function, serializer<int>, box &, int>::value);
  printf ("%d\n", (int) is_detected<to_function, serializer<int>, box &, box>::value);
  return 0;
}
