// Statics a program header defines whose initializers call: each one's
// dynamic initialization runs, though nothing names the variable (doctest's
// reporter registration shape).
#include <cstdio>
#include <string>
#include <map>
namespace reg {
inline std::map<std::string, int> &table () { static std::map<std::string, int> t; return t; }
inline int add (const char *n, int v) { table ()[n] = v; return 0; }
struct detail { static constexpr int consume (const int *, int) noexcept { return 0; } };
template <typename T> int addT (const char *n) { return add (n, (int) sizeof (T)); }
namespace {
struct Console { char c[3]; };
static const int r1 = detail::consume (&r1, addT<Console> ("console"));
static const int r2 = detail::consume (&r2, add ("xml", 7));
}
}
static int counted = (std::printf ("header static ran\n"), 0);
static const int folded = 5;   // a constant: nothing to run
