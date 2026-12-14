// An `auto` variable's initializer is part of its definition and is
// evaluated, even when the variable is first named inside decltype. The
// names it uses are odr-used and defined. nlohmann's `json j = 1` failed to
// link: `constexpr const auto& to_json = static_const<to_json_fn>::value`
// was first named in adl_serializer::to_json's trailing decltype while a
// constructor's enable_if was being tried, and static_const<...>::value
// was never emitted ("undeclared identifier").
#include <stdio.h>
#include "auto_variable_first_named_in_decltype.h"
int main () {
  printf ("%d\n", nl::make (21).v);
  printf ("%d\n", nl::make (5).v);
  return 0;
}
