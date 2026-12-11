// sizeof (T (X ...)) where X cannot begin a parameter declaration is a
// functional cast, not a function type: libcody's Assert expands to
// `sizeof (bool (EXPR))`, and pxx stopped with "expected a parameter type"
// (gcc cc1plus's libcody). The type-id forms stay types.
// g++ prints "1 1 1 8 8 4 1".
#include <cstdio>
#include <vector>
namespace n { typedef int I; }
int main ()
{
  std::vector<int> w;
  int x = 1;
  std::printf ("%zu %zu %zu %zu %zu %zu %zu\n",
               sizeof (bool (!w.empty ())), sizeof (bool (w.size () == 0)), sizeof (bool (x)),
               sizeof (int (*) (int)), sizeof (bool (*) ()), sizeof (n::I (x)),
               sizeof (bool (int)) > 0 ? (size_t) 1 : (size_t) 0);
  return 0;
}
