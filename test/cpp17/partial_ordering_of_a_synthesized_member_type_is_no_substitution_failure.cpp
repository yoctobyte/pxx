// Partial ordering substitutes synthesized types into the first template's
// parameter types ([temp.deduct.partial]); a member of one
// (`typename B::string_t &&`) is a unique type there, not a failure of the
// call being resolved. pxx left the failure set, so the call around the
// ordering (put_fn's operator(), whose return type resolves put) failed as
// a substitution failure: with JSON_HAS_FILESYSTEM, nlohmann/json's
// `json k = "x"` had no viable constructor.
#include <cstdio>
#include <filesystem>
#include <string>
#include <type_traits>
#include <utility>
namespace so {
struct J { using string_t = std::string; int k = 0; };
template <typename B, typename S, typename std::enable_if<std::is_constructible<typename B::string_t, S>::value, int>::type = 0>
void put (B &j, const S &) { j.k = 1; }
template <typename B> void put (B &j, typename B::string_t &&) { j.k = 2; }
template <typename B> void put (B &j, const std::filesystem::path &) { j.k = 3; }
struct put_fn {
  template <typename B, typename T>
  auto operator() (B &j, T &&v) const -> decltype (put (j, std::forward<T> (v)), void ()) { put (j, std::forward<T> (v)); }
};
}
int main () {
  so::J j;
  so::put_fn () (j, "x");
  std::printf ("%d\n", j.k);
}
