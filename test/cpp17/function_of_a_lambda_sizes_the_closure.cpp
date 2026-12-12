// std::function from a lambda: _Function_base::_Base_manager's
// __stored_locally asks sizeof(_Functor) of the closure class, which sema
// makes and the parser never opens. A guard that laid out only classes
// with a parsed body (cdfDefined) left the size unknown, so _Local_storage
// was no true_type/false_type and _M_create had no viable overload
// (std_function.h:217). The guard now refuses only a class whose body is
// still being parsed.
#include <stdio.h>
#include <functional>

int main ()
{
  int k = 5;
  std::function<int (int)> f = [k] (int x) { return x * k; };
  long big[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
  std::function<long ()> g = [big] () { long s = 0; for (long v : big) s += v; return s; };
  printf ("%d %ld\n", f (3), g ());
  return 0;
}
