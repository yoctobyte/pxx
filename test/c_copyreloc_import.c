/* An executable imports a VARIABLE a shared library defines, by copy
   relocation: libstdc++.so.6's type_info objects for std::exception and
   friends. Catch matching goes through type_info::__do_catch (Itanium
   vtable slot 4), the way a C++ runtime matches a handler, and the thrown
   object's what() through std::exception's vtable (slot 2). It was refused:
   "undefined reference to extern variable". Compared against gcc's build,
   which answers as g++'s own catch does (1 1 0).
   bug-c-an-executable-cannot-import-a-variable-from-a-shared-library */
#include <stdio.h>
#include "c_dynexport/stdc++.h"

typedef int (*do_catch_fn)(const void *self, const void *thrown, void **obj, unsigned outer);
typedef const char *(*what_fn)(const void *self);

static int do_catch(const void *catch_ti, const void *thrown_ti, void **obj)
{
  void **vptr = *(void ***)catch_ti;
  return ((do_catch_fn)vptr[4])(catch_ti, thrown_ti, obj, 1);
}

int main(void)
{
  void *e[4];                              /* sizeof(std::out_of_range) is 16 */
  void *p = e;
  _ZNSt12out_of_rangeC1EPKc(e, "copy relocation");
  printf("catch %d %d %d %d\n", do_catch(_ZTISt9exception, _ZTISt12out_of_range, &p),
         do_catch(_ZTISt11logic_error, _ZTISt12out_of_range, &p),
         do_catch(_ZTISt13runtime_error, _ZTISt12out_of_range, &p),
         do_catch(_ZTISt12out_of_range, _ZTISt12out_of_range, &p));
  printf("what: %s\n", ((what_fn)(*(void ***)e)[2])(e));
  /* the type_info's own name, read through the copy: "St12out_of_range" */
  printf("name: %s\n", ((const char **)_ZTISt12out_of_range)[1]);
  _ZNSt12out_of_rangeD1Ev(e);
  return 0;
}
