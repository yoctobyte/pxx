// `Entries::value_type (k, v)` where Entries is a typedef of a member of a
// concrete specialization (ninja's build_log.cc: typedef
// ExternalStringHashMap<LogEntry *>::Type Entries, an unordered_map). The
// parser cannot tell `value_type` is a type there and makes a call; sema
// failed with "`value_type` is not a value". The instance says it is a
// type, so the call is a functional cast: a construction for a class, a
// conversion for a scalar.
#include <stdio.h>
#include <map>
#include <string>

template <typename V> struct H { typedef std::map<std::string, V> Type; };

struct L {
  typedef H<int>::Type Entries;
  Entries e;
  int f ()
  {
    e.insert (Entries::value_type ("a", 7));
    e.insert (Entries::value_type (std::string ("b"), 9));
    Entries::size_type n = Entries::size_type (e.size ());
    return e["a"] * 100 + e["b"] * 10 + (int) n;
  }
};

int main ()
{
  L l;
  printf ("%d\n", l.f ());
  return 0;
}
