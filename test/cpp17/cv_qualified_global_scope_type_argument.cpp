// `const ::ns::T *` as a template argument: the template-template probe in
// CpParseTemplateArgs ran CpParseQualifier at `const`, which took it for a
// scope name (`const::`): "`const` is not a namespace or class".
// googletest's IsAProtocolMessage, `is_convertible<const T*, const
// ::proto2::Message*>`, so every googletest unit failed.
#include <stdio.h>
#include <type_traits>

namespace pr { struct M {}; }
struct D : pr::M {};
const ::pr::M *gp = 0;

template <typename T>
struct IsM : std::integral_constant<bool, std::is_convertible<const T *, const ::pr::M *>::value> {};
template <typename T>
struct IsV : std::integral_constant<bool, std::is_same<T, volatile ::pr::M>::value> {};

static int f (const ::pr::M *p, volatile ::pr::M *q) { return p == 0 && q == 0; }

int main ()
{
  printf ("%d %d %d %d\n", IsM<D>::value, IsM<int>::value, IsV<volatile pr::M>::value, f (gp, 0));
  return 0;
}
