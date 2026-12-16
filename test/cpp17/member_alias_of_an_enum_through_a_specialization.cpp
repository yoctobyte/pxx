// A member alias of an enumeration, reached through a class template
// specialization or a typedef of one (nlohmann's json::value_t::null,
// json = basic_json<>, value_t = detail::value_t): the enumerator was
// looked up again in the specialization's instance and not found.
#include <cstdio>
namespace d { enum class vt : unsigned char { null, object, array }; enum fm { cbor = 3, ubjson }; }
template <class T = int> struct B { using value_t = d::vt; using format_t = d::fm; T x; };
using json = B<>;
int main()
{
  json::value_t a = json::value_t::array;
  auto b = B<long>::value_t::object;
  int c = json::format_t::ubjson;
  switch (a) { case json::value_t::array: c += 10; break; default: break; }
  std::printf("%d %d %d\n", (int)a, (int)b, c);
  return 0;
}
