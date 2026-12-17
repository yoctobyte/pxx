// is_constructible<std::string, const K &> with K's conversion `explicit
// operator std::string () const` is true: direct-initialization takes explicit
// conversion functions to the class ([over.match.copy]/1.2). Only the
// constructors were tried, so it was false, and nlohmann's to_json for a
// CompatibleString did not apply (the unit-custom-key-type-explicit test's
// BasicJsonType (key) had no viable constructor).
#include <cstdio>
#include <string>
#include <type_traits>
struct kb { std::string m; kb (const char *v) : m (v) {} };
struct ke : kb { using kb::kb; explicit operator std::string () const { return m; } };
struct kf { std::string m; explicit operator std::string () const { return m; } };
int main () {
  const ke k ("ab");
  std::string s (k);
  std::printf ("%d %d %d %d %s\n", (int) std::is_constructible<std::string, const ke &>::value,
    (int) std::is_constructible<std::string, const kf &>::value, (int) std::is_convertible<const ke &, std::string>::value,
    (int) std::is_constructible<std::string, ke>::value, s.c_str ());
}
